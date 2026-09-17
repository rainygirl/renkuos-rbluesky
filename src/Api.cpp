#include "Api.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>

#include <cstdio>
#include <ctime>

static const char* kDefaultService = "https://bsky.social";


static BPath
SessionPath()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	path.Append("RBluesky");
	create_directory(path.Path(), 0700);
	path.Append("session");
	return path;
}


bool
Session::Load()
{
	BFile file(SessionPath().Path(), B_READ_ONLY);
	BMessage archive;
	if (file.InitCheck() != B_OK || archive.Unflatten(&file) != B_OK)
		return false;
	did = archive.GetString("did", "");
	handle = archive.GetString("handle", "");
	accessJwt = archive.GetString("accessJwt", "");
	refreshJwt = archive.GetString("refreshJwt", "");
	service = archive.GetString("service", kDefaultService);
	return Valid();
}


void
Session::Save() const
{
	BMessage archive;
	archive.AddString("did", did.c_str());
	archive.AddString("handle", handle.c_str());
	archive.AddString("accessJwt", accessJwt.c_str());
	archive.AddString("refreshJwt", refreshJwt.c_str());
	archive.AddString("service", service.c_str());
	BFile file(SessionPath().Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK) {
		file.SetPermissions(0600);
		archive.Flatten(&file);
	}
}


void
Session::Remove()
{
	BEntry(SessionPath().Path()).Remove();
}


std::string
ApiError::Text() const
{
	if (!message.empty())
		return message;
	return code;
}


Api::Api()
{
}


void
Api::SetSession(const Session& session)
{
	std::lock_guard<std::mutex> lock(fLock);
	fSession = session;
}


Session
Api::GetSession() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fSession;
}


bool
Api::HasSession() const
{
	std::lock_guard<std::mutex> lock(fLock);
	return fSession.Valid();
}


void
Api::SignOut()
{
	{
		std::lock_guard<std::mutex> lock(fLock);
		fSession = Session();
	}
	Session::Remove();
	fHttp.Close();
}


void
Api::_AdoptSessionJson(const Json& json, const std::string& fallbackService)
{
	Session session = GetSession();
	session.did = json["did"].Str(session.did);
	session.handle = json["handle"].Str(session.handle);
	session.accessJwt = json["accessJwt"].Str();
	session.refreshJwt = json["refreshJwt"].Str();
	session.service = fallbackService;
	const Json& services = json["didDoc"]["service"];
	for (const Json& service : services.Items()) {
		std::string id = service["id"].Str();
		if (id == "#atproto_pds" || id.find("#atproto_pds") != std::string::npos) {
			std::string endpoint = service["serviceEndpoint"].Str();
			if (endpoint.compare(0, 8, "https://") == 0)
				session.service = endpoint;
		}
	}
	while (!session.service.empty() && session.service.back() == '/')
		session.service.pop_back();
	SetSession(session);
	session.Save();
}


static void
ReadError(const HttpResponse& response, ApiError& error)
{
	if (!response.error.empty()) {
		error.code = "Network";
		error.message = response.error;
		return;
	}
	Json json = Json::Parse(response.body);
	error.code = json["error"].Str();
	error.message = json["message"].Str();
	if (error.Empty()) {
		char buffer[64];
		snprintf(buffer, sizeof(buffer), "HTTP %d", response.status);
		error.code = buffer;
	}
}


bool
Api::Login(const std::string& serviceUrl, const std::string& identifier,
	const std::string& password, const std::string& authFactorToken,
	ApiError& error)
{
	std::string service = serviceUrl.empty() ? kDefaultService : serviceUrl;
	while (!service.empty() && service.back() == '/')
		service.pop_back();

	Json body = Json::MakeObject();
	body.Set("identifier", identifier);
	body.Set("password", password);
	if (!authFactorToken.empty())
		body.Set("authFactorToken", authFactorToken);

	HttpHeaders headers;
	headers.push_back(std::make_pair("Content-Type", "application/json"));
	HttpResponse response = fHttp.Request("POST",
		service + "/xrpc/com.atproto.server.createSession", headers,
		body.Serialize());
	if (response.status != 200) {
		ReadError(response, error);
		return false;
	}
	bool ok;
	Json json = Json::Parse(response.body, &ok);
	if (!ok || json["accessJwt"].Str().empty()) {
		error.code = "BadResponse";
		error.message = "The server sent an unexpected response.";
		return false;
	}
	{
		std::lock_guard<std::mutex> lock(fLock);
		fSession = Session();
	}
	_AdoptSessionJson(json, service);
	return true;
}


bool
Api::_Refresh(ApiError& error)
{
	Session session = GetSession();
	HttpHeaders headers;
	headers.push_back(std::make_pair("Authorization",
		"Bearer " + session.refreshJwt));
	HttpResponse response = fHttp.Request("POST",
		session.service + "/xrpc/com.atproto.server.refreshSession", headers);
	if (response.status != 200) {
		ReadError(response, error);
		return false;
	}
	Json json = Json::Parse(response.body);
	if (json["accessJwt"].Str().empty()) {
		error.code = "BadResponse";
		return false;
	}
	_AdoptSessionJson(json, session.service);
	return true;
}


Json
Api::_Call(const std::string& method, const std::string& nsid,
	const std::string& query, const std::string& body, ApiError& error,
	bool allowRefresh)
{
	Session session = GetSession();
	if (fGuest) {
		session.service = "https://public.api.bsky.app";
		allowRefresh = false;
	} else if (!session.Valid()) {
		error.code = "AuthRequired";
		error.message = "Not signed in";
		return Json();
	}
	HttpHeaders headers;
	if (!fGuest)
		headers.push_back(std::make_pair("Authorization",
			"Bearer " + session.accessJwt));
	if (method == "POST")
		headers.push_back(std::make_pair("Content-Type", "application/json"));
	// Chat lives on a separate service the PDS proxies to.
	if (nsid.compare(0, 9, "chat.bsky") == 0)
		headers.push_back(std::make_pair("atproto-proxy",
			"did:web:api.bsky.chat#bsky_chat"));

	std::string url = session.service + "/xrpc/" + nsid;
	if (!query.empty())
		url += "?" + query;
	HttpResponse response = fHttp.Request(method, url, headers, body);

	if (response.status == 200) {
		if (response.body.empty())
			return Json::MakeObject();
		bool ok;
		Json json = Json::Parse(response.body, &ok);
		if (!ok) {
			error.code = "BadResponse";
			error.message = "The server sent an unexpected response.";
		}
		return json;
	}

	ReadError(response, error);
	if (allowRefresh && (error.code == "ExpiredToken"
			|| (response.status == 401 && error.code != "AuthMissing"))) {
		ApiError refreshError;
		if (_Refresh(refreshError)) {
			error = ApiError();
			return _Call(method, nsid, query, body, error, false);
		}
		if (refreshError.code == "ExpiredToken"
			|| refreshError.code == "InvalidToken") {
			error.code = "SessionExpired";
			error.message = "Your session has expired. Please sign in again.";
		}
	}
	return Json();
}


Json
Api::Get(const std::string& nsid, const Params& params, ApiError& error)
{
	std::string query;
	for (size_t i = 0; i < params.size(); i++) {
		if (params[i].second.empty())
			continue;
		if (!query.empty())
			query += "&";
		query += params[i].first + "=" + UrlEncode(params[i].second);
	}
	return _Call("GET", nsid, query, std::string(), error, true);
}


Json
Api::Post(const std::string& nsid, const Json& body, ApiError& error)
{
	return _Call("POST", nsid, std::string(), body.Serialize(), error, true);
}


std::string
Api::CreateRecord(const std::string& collection, const Json& record,
	ApiError& error)
{
	Json body = Json::MakeObject();
	body.Set("repo", GetSession().did);
	body.Set("collection", collection);
	body.Set("record", record);
	Json result = Post("com.atproto.repo.createRecord", body, error);
	return result["uri"].Str();
}


bool
Api::DeleteRecord(const std::string& collection, const std::string& rkey,
	ApiError& error)
{
	Json body = Json::MakeObject();
	body.Set("repo", GetSession().did);
	body.Set("collection", collection);
	body.Set("rkey", rkey);
	Post("com.atproto.repo.deleteRecord", body, error);
	return error.Empty();
}


std::string
NowIso()
{
	time_t now = time(nullptr);
	struct tm utc;
	gmtime_r(&now, &utc);
	char buffer[40];
	strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S.000Z", &utc);
	return buffer;
}
