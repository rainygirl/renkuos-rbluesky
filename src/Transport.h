#ifndef RBLUESKY_TRANSPORT_H
#define RBLUESKY_TRANSPORT_H

#include <SupportDefs.h>

#include <string>

// A byte stream to one host: plain TCP or TLS.
class Transport {
public:
	virtual				~Transport() {}

	// On failure returns false and fills error.
	virtual bool		Connect(const std::string& host, int port,
							std::string& error) = 0;
	virtual ssize_t		Read(void* buffer, size_t size) = 0;
	virtual ssize_t		Write(const void* buffer, size_t size) = 0;
	virtual bool		IsConnected() const = 0;

	// A TLS transport: BSecureSocket, or OpenSSL when the network kit has no
	// TLS. `tls` false gives a plain BSocket.
	static Transport*	Create(bool tls);
};

#endif
