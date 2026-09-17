#ifndef RBLUESKY_HTTP_H
#define RBLUESKY_HTTP_H

#include <string>
#include <utility>
#include <vector>

class BSocket;

struct HttpResponse {
	int			status = 0;
	std::string	contentType;
	std::string	location;
	std::string	body;
	std::string	error;		// transport failure; empty when a response arrived
};

typedef std::vector<std::pair<std::string, std::string> > HttpHeaders;

// One persistent HTTP/1.1 connection over BSecureSocket, reused across
// requests to the same host. A TLS handshake costs close to a second on a
// 1.33 GHz Atom, so keeping the socket open is most of what makes the app
// feel responsive. Not thread safe: give each thread its own client.
class HttpClient {
public:
						HttpClient();
						~HttpClient();

	// url is absolute (https:// or http://). Follows up to 4 redirects for GET.
	HttpResponse		Request(const std::string& method, const std::string& url,
							const HttpHeaders& headers = HttpHeaders(),
							const std::string& body = std::string());

	void				Close();

private:
	bool				_Connect(bool tls, const std::string& host, int port,
							std::string& error);
	bool				_Exchange(const std::string& request,
							HttpResponse& response, bool& reusable);
	bool				_ReadMore(std::string& buffer);

	BSocket*			fSocket;
	std::string			fHost;
	int					fPort;
	bool				fTls;
	std::string			fPending;
};

#endif
