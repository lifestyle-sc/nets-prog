#ifndef NETLIB
#define NETLIB

// C STD
#include <netdb.h>

namespace learningnet {

void printaddrinfo(addrinfo *const addinfo);

int runner();

} // namespace learningnet

#endif