#include "Transport.h"

#include <NetworkAddress.h>
#include <SecureSocket.h>
#include <Socket.h>

#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <mutex>

static const bigtime_t kTimeout = 30000000;


// ---- BSocket / BSecureSocket --------------------------------------------------

namespace {

class KitTransport : public Transport {
public:
	KitTransport(bool tls)
		:
		fSocket(tls ? new BSecureSocket : new BSocket)
	{
	}

	~KitTransport()
	{
		delete fSocket;
	}

	bool Connect(const std::string& host, int port, std::string& error) override
	{
		BNetworkAddress address(host.c_str(), port);
		if (address.InitCheck() != B_OK) {
			error = "Could not resolve " + host;
			return false;
		}
		status_t status = fSocket->Connect(address, kTimeout);
		fStatus = status;
		if (status != B_OK) {
			error = std::string("Could not connect to ") + host + ": "
				+ strerror(status);
			return false;
		}
		fSocket->SetTimeout(kTimeout);
		return true;
	}

	ssize_t Read(void* buffer, size_t size) override
	{
		return fSocket->Read(buffer, size);
	}

	ssize_t Write(const void* buffer, size_t size) override
	{
		return fSocket->Write(buffer, size);
	}

	bool IsConnected() const override
	{
		return fSocket->IsConnected();
	}

	status_t LastStatus() const { return fStatus; }

private:
	BSocket*	fSocket;
	status_t	fStatus = B_OK;
};


// ---- OpenSSL loaded at run time ----------------------------------------------------
//
// Only the handful of calls needed for a verified client connection. dlopen()
// keeps libssl an optional dependency: systems whose network kit has TLS never
// load it.

struct OpenSsl {
	void*	(*TLS_client_method)();
	void*	(*SSL_CTX_new)(void*);
	void	(*SSL_CTX_set_verify)(void*, int, void*);
	int		(*SSL_CTX_load_verify_locations)(void*, const char*, const char*);
	int		(*SSL_CTX_set_default_verify_paths)(void*);
	void*	(*SSL_new)(void*);
	void	(*SSL_free)(void*);
	int		(*SSL_set_fd)(void*, int);
	long	(*SSL_ctrl)(void*, int, long, void*);
	int		(*SSL_set1_host)(void*, const char*);
	int		(*SSL_connect)(void*);
	int		(*SSL_read)(void*, void*, int);
	int		(*SSL_write)(void*, const void*, int);
	int		(*SSL_shutdown)(void*);
	void*	context;
	bool	loaded;
};

OpenSsl sOpenSsl;
std::mutex sOpenSslLock;

bool
LoadOpenSsl()
{
	std::lock_guard<std::mutex> lock(sOpenSslLock);
	if (sOpenSsl.loaded)
		return sOpenSsl.context != nullptr;
	sOpenSsl.loaded = true;

	void* ssl = dlopen("libssl.so.3", RTLD_NOW);
	if (ssl == nullptr)
		return false;

	bool ok = true;
	auto bind = [&](const char* name) {
		void* symbol = dlsym(ssl, name);
		ok = ok && symbol != nullptr;
		return symbol;
	};
	OpenSsl& o = sOpenSsl;
	o.TLS_client_method = (void* (*)())bind("TLS_client_method");
	o.SSL_CTX_new = (void* (*)(void*))bind("SSL_CTX_new");
	o.SSL_CTX_set_verify = (void (*)(void*, int, void*))bind("SSL_CTX_set_verify");
	o.SSL_CTX_load_verify_locations = (int (*)(void*, const char*, const char*))
		bind("SSL_CTX_load_verify_locations");
	o.SSL_CTX_set_default_verify_paths = (int (*)(void*))
		bind("SSL_CTX_set_default_verify_paths");
	o.SSL_new = (void* (*)(void*))bind("SSL_new");
	o.SSL_free = (void (*)(void*))bind("SSL_free");
	o.SSL_set_fd = (int (*)(void*, int))bind("SSL_set_fd");
	o.SSL_ctrl = (long (*)(void*, int, long, void*))bind("SSL_ctrl");
	o.SSL_set1_host = (int (*)(void*, const char*))bind("SSL_set1_host");
	o.SSL_connect = (int (*)(void*))bind("SSL_connect");
	o.SSL_read = (int (*)(void*, void*, int))bind("SSL_read");
	o.SSL_write = (int (*)(void*, const void*, int))bind("SSL_write");
	o.SSL_shutdown = (int (*)(void*))bind("SSL_shutdown");
	if (!ok)
		return false;

	void* context = o.SSL_CTX_new(o.TLS_client_method());
	if (context == nullptr)
		return false;
	// SSL_VERIFY_PEER; certificates from Haiku's ca_root_certificates package.
	o.SSL_CTX_set_verify(context, 1, nullptr);
	if (o.SSL_CTX_load_verify_locations(context,
			"/boot/system/data/ssl/CARootCertificates.pem", nullptr) != 1)
		o.SSL_CTX_set_default_verify_paths(context);
	o.context = context;
	return true;
}


class OpenSslTransport : public Transport {
public:
	~OpenSslTransport()
	{
		if (fSsl != nullptr) {
			sOpenSsl.SSL_shutdown(fSsl);
			sOpenSsl.SSL_free(fSsl);
		}
		if (fFd >= 0)
			close(fFd);
	}

	bool Connect(const std::string& host, int port, std::string& error) override
	{
		struct addrinfo hints;
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_STREAM;
		char service[16];
		snprintf(service, sizeof(service), "%d", port);
		struct addrinfo* result = nullptr;
		if (getaddrinfo(host.c_str(), service, &hints, &result) != 0
			|| result == nullptr) {
			error = "Could not resolve " + host;
			return false;
		}
		for (struct addrinfo* info = result; info != nullptr;
				info = info->ai_next) {
			int fd = socket(info->ai_family, info->ai_socktype,
				info->ai_protocol);
			if (fd < 0)
				continue;
			struct timeval timeout = { kTimeout / 1000000, 0 };
			setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
			setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
			if (connect(fd, info->ai_addr, info->ai_addrlen) == 0) {
				fFd = fd;
				break;
			}
			close(fd);
		}
		freeaddrinfo(result);
		if (fFd < 0) {
			error = std::string("Could not connect to ") + host + ": "
				+ strerror(errno);
			return false;
		}

		fSsl = sOpenSsl.SSL_new(sOpenSsl.context);
		if (fSsl == nullptr) {
			error = "TLS setup failed";
			return false;
		}
		sOpenSsl.SSL_set_fd(fSsl, fFd);
		// SSL_set_tlsext_host_name() is a macro over SSL_ctrl:
		// SSL_CTRL_SET_TLSEXT_HOSTNAME (55), TLSEXT_NAMETYPE_host_name (0).
		sOpenSsl.SSL_ctrl(fSsl, 55, 0, (void*)host.c_str());
		sOpenSsl.SSL_set1_host(fSsl, host.c_str());
		if (sOpenSsl.SSL_connect(fSsl) != 1) {
			error = "TLS handshake with " + host + " failed";
			return false;
		}
		fConnected = true;
		return true;
	}

	ssize_t Read(void* buffer, size_t size) override
	{
		int got = sOpenSsl.SSL_read(fSsl, buffer, (int)size);
		if (got <= 0)
			fConnected = false;
		return got;
	}

	ssize_t Write(const void* buffer, size_t size) override
	{
		int sent = sOpenSsl.SSL_write(fSsl, buffer, (int)size);
		if (sent <= 0)
			fConnected = false;
		return sent;
	}

	bool IsConnected() const override
	{
		return fConnected;
	}

private:
	int		fFd = -1;
	void*	fSsl = nullptr;
	bool	fConnected = false;
};


// Once the kit reported that it cannot do TLS, go straight to OpenSSL.
bool sKitHasNoTls = false;


// Tries BSecureSocket first; on B_NOT_SUPPORTED switches to OpenSSL for good.
class TlsTransport : public Transport {
public:
	~TlsTransport()
	{
		delete fInner;
	}

	bool Connect(const std::string& host, int port, std::string& error) override
	{
		if (!sKitHasNoTls) {
			KitTransport* kit = new KitTransport(true);
			if (kit->Connect(host, port, error)) {
				fInner = kit;
				return true;
			}
			status_t status = kit->LastStatus();
			delete kit;
			// The no-TLS network kit answers B_UNSUPPORTED; accept the
			// neighbouring "not supported" codes too.
			if (status != B_UNSUPPORTED && status != B_NOT_SUPPORTED
				&& status != EOPNOTSUPP && status != ENOTSUP)
				return false;
			sKitHasNoTls = true;
		}
		if (!LoadOpenSsl()) {
			error = "HTTPS is not available: this system's network kit has no "
				"TLS and libssl.so.3 (the openssl3 package) was not found";
			return false;
		}
		OpenSslTransport* openssl = new OpenSslTransport;
		if (!openssl->Connect(host, port, error)) {
			delete openssl;
			return false;
		}
		fInner = openssl;
		return true;
	}

	ssize_t Read(void* buffer, size_t size) override
	{
		return fInner->Read(buffer, size);
	}

	ssize_t Write(const void* buffer, size_t size) override
	{
		return fInner->Write(buffer, size);
	}

	bool IsConnected() const override
	{
		return fInner != nullptr && fInner->IsConnected();
	}

private:
	Transport*	fInner = nullptr;
};

} // namespace


Transport*
Transport::Create(bool tls)
{
	if (tls)
		return new TlsTransport;
	return new KitTransport(false);
}
