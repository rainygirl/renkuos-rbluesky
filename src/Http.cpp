#include "Http.h"

#include <NetworkAddress.h>
#include <SecureSocket.h>
#include <Socket.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

static const bigtime_t kTimeout = 30000000;
static const size_t kMaxBody = 32 * 1024 * 1024;


static bool
ParseUrl(const std::string& url, bool& tls, std::string& host, int& port,
	std::string& path)
{
	size_t start;
	if (url.compare(0, 8, "https://") == 0) {
		tls = true;
		port = 443;
		start = 8;
	} else if (url.compare(0, 7, "http://") == 0) {
		tls = false;
		port = 80;
		start = 7;
	} else
		return false;

	size_t slash = url.find('/', start);
	std::string authority = url.substr(start,
		slash == std::string::npos ? std::string::npos : slash - start);
	path = slash == std::string::npos ? "/" : url.substr(slash);
	size_t colon = authority.find(':');
	if (colon != std::string::npos) {
		port = atoi(authority.c_str() + colon + 1);
		authority.resize(colon);
	}
	host = authority;
	return !host.empty();
}


HttpClient::HttpClient()
	:
	fSocket(nullptr),
	fPort(0),
	fTls(false)
{
}


HttpClient::~HttpClient()
{
	Close();
}


void
HttpClient::Close()
{
	delete fSocket;
	fSocket = nullptr;
	fPending.clear();
}


bool
HttpClient::_Connect(bool tls, const std::string& host, int port,
	std::string& error)
{
	if (fSocket != nullptr && fTls == tls && fHost == host && fPort == port
		&& fSocket->IsConnected())
		return true;

	Close();
	BNetworkAddress address(host.c_str(), port);
	if (address.InitCheck() != B_OK) {
		error = "Could not resolve " + host;
		return false;
	}
	BSocket* socket = tls ? new BSecureSocket : new BSocket;
	status_t status = socket->Connect(address, kTimeout);
	if (status != B_OK) {
		delete socket;
		error = std::string("Could not connect to ") + host + ": "
			+ strerror(status);
		return false;
	}
	socket->SetTimeout(kTimeout);
	fSocket = socket;
	fTls = tls;
	fHost = host;
	fPort = port;
	return true;
}


bool
HttpClient::_ReadMore(std::string& buffer)
{
	char chunk[16384];
	ssize_t got = fSocket->Read(chunk, sizeof(chunk));
	if (got <= 0)
		return false;
	buffer.append(chunk, got);
	return true;
}


bool
HttpClient::_Exchange(const std::string& request, HttpResponse& response,
	bool& reusable)
{
	reusable = false;
	size_t written = 0;
	while (written < request.size()) {
		ssize_t sent = fSocket->Write(request.data() + written,
			request.size() - written);
		if (sent <= 0)
			return false;
		written += sent;
	}

	std::string buffer;
	buffer.swap(fPending);
	size_t headerEnd;
	while ((headerEnd = buffer.find("\r\n\r\n")) == std::string::npos) {
		if (buffer.size() > 65536 || !_ReadMore(buffer))
			return false;
	}

	std::string head = buffer.substr(0, headerEnd);
	buffer.erase(0, headerEnd + 4);

	size_t lineEnd = head.find("\r\n");
	std::string statusLine = head.substr(0, lineEnd);
	size_t space = statusLine.find(' ');
	if (statusLine.compare(0, 5, "HTTP/") != 0 || space == std::string::npos)
		return false;
	response.status = atoi(statusLine.c_str() + space + 1);

	long long contentLength = -1;
	bool chunked = false;
	bool close = statusLine.compare(0, 8, "HTTP/1.0") == 0;
	size_t pos = lineEnd == std::string::npos ? head.size() : lineEnd + 2;
	while (pos < head.size()) {
		size_t end = head.find("\r\n", pos);
		if (end == std::string::npos)
			end = head.size();
		std::string line = head.substr(pos, end - pos);
		pos = end + 2;
		size_t colon = line.find(':');
		if (colon == std::string::npos)
			continue;
		std::string name = line.substr(0, colon);
		size_t valueStart = line.find_first_not_of(" \t", colon + 1);
		std::string value = valueStart == std::string::npos
			? std::string() : line.substr(valueStart);
		if (strcasecmp(name.c_str(), "content-length") == 0)
			contentLength = atoll(value.c_str());
		else if (strcasecmp(name.c_str(), "transfer-encoding") == 0)
			chunked = strcasestr(value.c_str(), "chunked") != nullptr;
		else if (strcasecmp(name.c_str(), "connection") == 0)
			close = strcasestr(value.c_str(), "close") != nullptr;
		else if (strcasecmp(name.c_str(), "content-type") == 0)
			response.contentType = value;
		else if (strcasecmp(name.c_str(), "location") == 0)
			response.location = value;
	}

	if (chunked) {
		std::string body;
		while (true) {
			size_t sizeEnd;
			while ((sizeEnd = buffer.find("\r\n")) == std::string::npos) {
				if (!_ReadMore(buffer))
					return false;
			}
			unsigned long size = strtoul(buffer.c_str(), nullptr, 16);
			buffer.erase(0, sizeEnd + 2);
			if (size == 0) {
				// Trailers, then the final blank line.
				size_t trailerEnd;
				while ((trailerEnd = buffer.find("\r\n")) != 0) {
					if (trailerEnd != std::string::npos) {
						buffer.erase(0, trailerEnd + 2);
						continue;
					}
					if (!_ReadMore(buffer))
						return false;
				}
				buffer.erase(0, 2);
				break;
			}
			if (body.size() + size > kMaxBody)
				return false;
			while (buffer.size() < size + 2) {
				if (!_ReadMore(buffer))
					return false;
			}
			body.append(buffer, 0, size);
			buffer.erase(0, size + 2);
		}
		response.body.swap(body);
	} else if (contentLength >= 0) {
		if ((size_t)contentLength > kMaxBody)
			return false;
		while (buffer.size() < (size_t)contentLength) {
			if (!_ReadMore(buffer))
				return false;
		}
		response.body = buffer.substr(0, contentLength);
		buffer.erase(0, contentLength);
	} else if (response.status == 204 || response.status == 304) {
		response.body.clear();
	} else {
		while (_ReadMore(buffer)) {
			if (buffer.size() > kMaxBody)
				return false;
		}
		response.body.swap(buffer);
		buffer.clear();
		close = true;
	}

	fPending.swap(buffer);
	reusable = !close;
	return true;
}


HttpResponse
HttpClient::Request(const std::string& method, const std::string& originalUrl,
	const HttpHeaders& headers, const std::string& body)
{
	std::string url = originalUrl;
	for (int redirect = 0; redirect < 5; redirect++) {
		HttpResponse response;
		bool tls;
		std::string host, path;
		int port;
		if (!ParseUrl(url, tls, host, port, path)) {
			response.error = "Unsupported URL: " + url;
			return response;
		}

		std::string request = method + " " + path + " HTTP/1.1\r\nHost: " + host
			+ "\r\nUser-Agent: RBluesky/1.0 (Haiku)\r\nAccept-Encoding: identity\r\n";
		for (size_t i = 0; i < headers.size(); i++)
			request += headers[i].first + ": " + headers[i].second + "\r\n";
		if (!body.empty() || method == "POST") {
			char length[32];
			snprintf(length, sizeof(length), "%lu", (unsigned long)body.size());
			request += std::string("Content-Length: ") + length + "\r\n";
		}
		request += "\r\n";
		request += body;

		// A reused connection may have been closed by the server while idle;
		// that shows up as a failed exchange, and deserves one fresh retry.
		bool ok = false;
		for (int attempt = 0; attempt < 2 && !ok; attempt++) {
			bool wasOpen = fSocket != nullptr;
			if (!_Connect(tls, host, port, response.error))
				return response;
			bool reusable;
			response = HttpResponse();
			ok = _Exchange(request, response, reusable);
			if (!ok || !reusable)
				Close();
			if (!ok && !wasOpen)
				break;
		}
		if (!ok) {
			response.error = "Connection to " + host + " failed";
			return response;
		}

		if (method == "GET" && response.status >= 300 && response.status < 400
			&& !response.location.empty()) {
			if (response.location.compare(0, 4, "http") == 0)
				url = response.location;
			else if (!response.location.empty() && response.location[0] == '/')
				url = std::string(tls ? "https://" : "http://") + host
					+ response.location;
			else
				return response;
			continue;
		}
		return response;
	}
	HttpResponse response;
	response.error = "Too many redirects";
	return response;
}
