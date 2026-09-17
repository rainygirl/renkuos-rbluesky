#ifndef RBLUESKY_API_H
#define RBLUESKY_API_H

#include "Http.h"
#include "Json.h"

#include <mutex>
#include <string>
#include <utility>
#include <vector>

struct Session {
	std::string	did;
	std::string	handle;
	std::string	accessJwt;
	std::string	refreshJwt;
	std::string	service;		// PDS endpoint, e.g. https://xyz.host.bsky.network

	bool		Valid() const { return !did.empty() && !refreshJwt.empty(); }
	bool		Load();
	void		Save() const;
	static void	Remove();
};

typedef std::vector<std::pair<std::string, std::string> > Params;

struct ApiError {
	std::string	code;			// XRPC "error", or "Network"
	std::string	message;

	bool		Empty() const { return code.empty() && message.empty(); }
	std::string	Text() const;
};

// Speaks XRPC to the account's PDS. Every call blocks, so use it from the
// API worker thread only; Session() may be read from any thread.
class Api {
public:
						Api();

	void				SetSession(const Session& session);
	Session				GetSession() const;
	bool				HasSession() const;
	void				SignOut();
	// Signed-out browsing through the public AppView (Discover, profiles,
	// threads). Used by RBLUESKY_PUBLIC_VIEW=1 to check rendering.
	void				SetGuest(bool guest) { fGuest = guest; }
	bool				IsGuest() const { return fGuest; }

	// identifier: handle or email. service: https://bsky.social or a PDS.
	bool				Login(const std::string& service,
							const std::string& identifier,
							const std::string& password,
							const std::string& authFactorToken, ApiError& error);

	Json				Get(const std::string& nsid, const Params& params,
							ApiError& error);
	Json				Post(const std::string& nsid, const Json& body,
							ApiError& error);

	// com.atproto.repo.createRecord / deleteRecord for the signed-in repo.
	std::string			CreateRecord(const std::string& collection,
							const Json& record, ApiError& error);
	bool				DeleteRecord(const std::string& collection,
							const std::string& rkey, ApiError& error);

private:
	Json				_Call(const std::string& method, const std::string& nsid,
							const std::string& query, const std::string& body,
							ApiError& error, bool allowRefresh);
	bool				_Refresh(ApiError& error);
	void				_AdoptSessionJson(const Json& json,
							const std::string& fallbackService);

	HttpClient			fHttp;
	mutable std::mutex	fLock;
	Session				fSession;
	bool				fGuest = false;
};

// Current time as an AT Protocol datetime, for record createdAt.
std::string NowIso();

#endif
