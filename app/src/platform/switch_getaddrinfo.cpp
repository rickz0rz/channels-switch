// A wrapper for getaddrinfo on the Switch. The link option --wrap=getaddrinfo sends all calls here,
// also the calls from FFmpeg.
//
// Some resolvers ignore the socket type and the protocol in the hints. Ryujinx is one of them.
// FFmpeg then calls socket() with a protocol that does not agree with the socket type, and the call
// fails with EPROTOTYPE. This wrapper writes the values from the hints into each result.
// On a resolver that obeys the hints, the wrapper changes nothing.

#ifdef __SWITCH__

#include <netdb.h>

extern "C" {

int __real_getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res);

int __wrap_getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res)
{
    int status = __real_getaddrinfo(node, service, hints, res);
    if (status != 0 || hints == nullptr || res == nullptr) {
        return status;
    }
    for (struct addrinfo* ai = *res; ai != nullptr; ai = ai->ai_next) {
        if (hints->ai_socktype != 0) {
            ai->ai_socktype = hints->ai_socktype;
        }
        if (hints->ai_protocol != 0 || hints->ai_socktype != 0) {
            ai->ai_protocol = hints->ai_protocol;
        }
    }
    return status;
}

}  // extern "C"

#endif  // __SWITCH__
