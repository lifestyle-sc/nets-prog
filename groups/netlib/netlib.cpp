#include <netlib.h>

// C++ STD
#include <iostream>
#include <string>

// C STD
#include <arpa/inet.h>
#include <cstring>
#include <netdb.h>
#include <sys/socket.h>

namespace learningnet {

namespace {
static constexpr std::string PORT = "3040";
static constexpr int BACKLOG = 10;
} // namespace

void printaddrinfo(addrinfo *const addinfo) {
    char ipstr[INET6_ADDRSTRLEN];
    addrinfo *curr = addinfo;
    while (curr) {
        void *addr;
        std::string ipver;
        struct sockaddr_in *ipv4;
        struct sockaddr_in6 *ipv6;

        // get the pointer to the address itself,
        // different fields in IPv4 and IPv6:
        if (curr->ai_family == AF_INET) { // IPv4
            ipv4 = (struct sockaddr_in *)curr->ai_addr;
            addr = &(ipv4->sin_addr);
            ipver = "IPv4";
        } else { // IPv6
            ipv6 = (struct sockaddr_in6 *)curr->ai_addr;
            addr = &(ipv6->sin6_addr);
            ipver = "IPv6";
        }

        // convert the IP to a string and print it:
        inet_ntop(curr->ai_family, addr, ipstr, sizeof(ipstr));
        std::cout << ipver << ": " << ipstr << std::endl;
        curr = curr->ai_next;
    }
}

int runner() {
    struct addrinfo hints;
    struct addrinfo *servinfo;

    memset(&hints, 0, sizeof(addrinfo));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    if (int status = getaddrinfo(nullptr, PORT.c_str(), &hints, &servinfo); status != 0) {
        std::cerr << "gai error: " << gai_strerror(status) << std::endl;
        return 1;
    }
    printaddrinfo(servinfo);

    // get a socket descriptor
    auto sockfd = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if (sockfd == -1) {
        std::cerr << "Error occurred with establishing a socket" << std::endl;
        return 1;
    }

    // bind to a port
    auto bindstatus = bind(sockfd, servinfo->ai_addr, servinfo->ai_addrlen);
    if (bindstatus == -1) {
        std::cerr << "Error occurred with bind socket to a port: " << PORT << std::endl;
        return 1;
    }

    // make a connection to a server
    // auto connectstatus = connect(sockfd, servinfo->ai_addr, servinfo->ai_addrlen);
    // if (connectstatus == -1) {
    //     std::cerr << "Error occurred while trying to establish a connection" << std::endl;
    //     return 1;
    // }

    // listen on incoming connection
    auto listenstatus = listen(sockfd, BACKLOG);
    if (listenstatus == -1) {
        std::cerr << "Error occurred while trying to listen on socket: " << sockfd << std::endl;
        return 1;
    }

    struct sockaddr_storage their_addr;
    socklen_t their_addr_size = sizeof(their_addr);

    auto theirfd = accept(sockfd, reinterpret_cast<sockaddr *>(&their_addr), &their_addr_size);
    if (theirfd == -1) {
        std::cerr << "Error occurred while trying to accept connection" << std::endl;
        return 1;
    }

    freeaddrinfo(servinfo);

    return 0;
}

} // namespace learningnet