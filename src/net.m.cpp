// C++ STD
#include <arpa/inet.h>
#include <asm-generic/socket.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
static constexpr std::string PORT = "3040";
static constexpr int BACKLOG = 10;
static const std::string RESPONSE = "Hello from Kay's setup";
static constexpr int MAXDATASIZE = 100;
static constexpr std::string CLIENT = "client";
static constexpr std::string SERVER = "server";
static constexpr std::string TCP = "tcp";
static constexpr std::string UDP = "udp";
} // namespace

void sig_child_handler(int s) {
    (void)s;

    int saved_errno = errno;

    while (waitpid(-1, nullptr, WNOHANG) > 0)
        ;

    errno = saved_errno;
}

void *get_in_addr(struct sockaddr *sa) {
    if (sa->sa_family == AF_INET) {
        return &(reinterpret_cast<struct sockaddr_in *>(sa)->sin_addr);
    }
    return &(reinterpret_cast<struct sockaddr_in6 *>(sa)->sin6_addr);
}

int server() {
    struct addrinfo hints;
    struct addrinfo *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE; // Use my IP

    if (auto rv = getaddrinfo(nullptr, PORT.c_str(), &hints, &servinfo); rv == -1) {
        std::cerr << "Server: error " << gai_strerror(rv) << std::endl;
        return 1;
    }

    struct addrinfo *connectedinfo = servinfo;
    int sockfd = -1;
    int optyes = 1;
    for (; connectedinfo != nullptr; connectedinfo = connectedinfo->ai_next) {
        if (sockfd = socket(connectedinfo->ai_family, connectedinfo->ai_socktype,
                            connectedinfo->ai_protocol);
            sockfd == -1) {
            perror("Server: Socket creation failed!");
            continue;
        }

        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optyes, sizeof(int)) == -1) {
            perror("Server: setsockopt failed!");
            exit(1);
        }

        if (bind(sockfd, connectedinfo->ai_addr, connectedinfo->ai_addrlen) == -1) {
            close(sockfd);
            perror("Server: Error occured while trying to bind to socket!");
            continue;
        }

        break;
    }

    freeaddrinfo(servinfo);

    if (connectedinfo == nullptr) {
        std::cerr << "Server: Failed to bind!" << std::endl;
        exit(1);
    }

    if (listen(sockfd, BACKLOG) == -1) {
        std::cerr << "Server: Failed to listen on port!" << std::endl;
        exit(1);
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sig_child_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, nullptr) == -1) {
        perror("Server: sigaction failure");
        exit(1);
    }

    std::cout << "Server: waiting for connection...." << std::endl;

    struct sockaddr_storage their_addr;
    socklen_t their_addr_size = sizeof(their_addr);
    while (1) {
        int newfd =
            accept(sockfd, reinterpret_cast<struct sockaddr *>(&their_addr), &their_addr_size);
        if (newfd == -1) {
            perror("Server: Unable to accept connection");
            continue;
        }

        char ipstr[INET6_ADDRSTRLEN];
        inet_ntop(their_addr.ss_family,
                  get_in_addr(reinterpret_cast<struct sockaddr *>(&their_addr)), ipstr,
                  sizeof(ipstr));
        std::cout << "Got connection from " << ipstr << std::endl;

        if (!fork()) {
            close(sockfd);
            if (send(newfd, RESPONSE.c_str(), RESPONSE.size(), 0) == -1) {
                perror("Server: issue occured with sending message!");
            }
            close(newfd);
            exit(0);
        }
        close(newfd);
    }
    return 0;
}

int client(const std::string &hostname) {
    struct addrinfo hints;
    struct addrinfo *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (auto rv = getaddrinfo(hostname.c_str(), PORT.c_str(), &hints, &servinfo) == -1) {
        std::cerr << "Client: error " << gai_strerror(rv) << std::endl;
        return 1;
    }

    struct addrinfo *connectedinfo = servinfo;
    int sockfd = -1;
    char ipstr[INET6_ADDRSTRLEN];
    for (; connectedinfo != nullptr; connectedinfo = connectedinfo->ai_next) {
        if (sockfd = socket(connectedinfo->ai_family, connectedinfo->ai_socktype,
                            connectedinfo->ai_protocol);
            sockfd == -1) {
            perror("Client: socket");
            continue;
        }

        inet_ntop(connectedinfo->ai_family, get_in_addr(connectedinfo->ai_addr), ipstr,
                  sizeof(ipstr));
        std::cout << "Client: attempting connection to " << ipstr << std::endl;

        if (connect(sockfd, connectedinfo->ai_addr, connectedinfo->ai_addrlen) == -1) {
            perror("Client connect");
            close(sockfd);
            continue;
        }
        break;
    }

    if (connectedinfo == nullptr) {
        std::cerr << "Client: Unable to connect to server" << std::endl;
        freeaddrinfo(servinfo);
        return 2;
    }

    inet_ntop(connectedinfo->ai_family, get_in_addr(connectedinfo->ai_addr), ipstr, sizeof(ipstr));
    std::cout << "Client: connected to " << ipstr << std::endl;

    freeaddrinfo(servinfo);

    char buf[MAXDATASIZE];
    long numbytesrecv = 0;
    if (numbytesrecv = recv(sockfd, buf, MAXDATASIZE - 1, 0); numbytesrecv == -1) {
        perror("Client: recv");
        exit(1);
    }

    buf[numbytesrecv] = '\0';

    std::cout << "Client: received " << buf << std::endl;

    close(sockfd);

    return 0;
}

int listener() {
    struct addrinfo hints;
    struct addrinfo *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET6;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;

    if (auto rv = getaddrinfo(nullptr, PORT.c_str(), &hints, &servinfo); rv == -1) {
        std::cerr << "Listener: Error occured " << gai_strerror(rv) << std::endl;
        return 1;
    }

    struct addrinfo *connectedinfo = servinfo;
    int sockfd = 0;
    for (; connectedinfo != nullptr; connectedinfo = connectedinfo->ai_next) {
        if (sockfd = socket(connectedinfo->ai_family, connectedinfo->ai_socktype,
                            connectedinfo->ai_protocol);
            sockfd == -1) {
            perror("Listener: socket ");
            continue;
        }

        if (bind(sockfd, connectedinfo->ai_addr, connectedinfo->ai_addrlen) == -1) {
            close(sockfd);
            perror("Listener: bind");
            continue;
        }
        break;
    }

    freeaddrinfo(servinfo);

    if (connectedinfo == nullptr) {
        std::cerr << "Listener: Unable to bind to a socket" << std::endl;
        return 2;
    }

    std::cout << "Listener: waiting to listen from...." << std::endl;

    struct sockaddr_storage their_addr;
    socklen_t their_addr_len = sizeof(their_addr);
    char buf[MAXDATASIZE];
    long numbytes = 0;
    while (1) {
        if (numbytes = recvfrom(sockfd, buf, MAXDATASIZE - 1, 0,
                                reinterpret_cast<struct sockaddr *>(&their_addr), &their_addr_len);
            numbytes == -1) {
            perror("Listener: recvfrom");
            exit(1);
        }

        if (std::string(buf, static_cast<size_t>(numbytes)) == "stop") {
            break;
        }
        char s[INET6_ADDRSTRLEN];
        inet_ntop(their_addr.ss_family,
                  get_in_addr(reinterpret_cast<struct sockaddr *>(&their_addr)), s, sizeof(s));
        std::cout << "Listener: recieved packet from " << s << std::endl;
        std::cout << "Listener: packet is " << numbytes << " long" << std::endl;
        buf[numbytes] = '\0';
        std::cout << "Listener: packet contains <" << buf << ">" << std::endl;
    }

    close(sockfd);

    return 0;
}

int talker(const std::string &hostname, const std::string &message) {
    struct addrinfo hints;
    struct addrinfo *servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET6;
    hints.ai_socktype = SOCK_DGRAM;

    if (auto rv = getaddrinfo(hostname.c_str(), PORT.c_str(), &hints, &servinfo); rv == -1) {
        std::cerr << "Talker: error occurred " << gai_strerror(rv) << std::endl;
        return 1;
    }

    struct addrinfo *connectedinfo = servinfo;
    int sockfd = 0;
    for (; connectedinfo != nullptr; connectedinfo = connectedinfo->ai_next) {
        if (sockfd = socket(connectedinfo->ai_family, connectedinfo->ai_socktype,
                            connectedinfo->ai_protocol);
            sockfd == -1) {
            perror("Talker: socket");
            continue;
        }
        break;
    }

    if (connectedinfo == nullptr) {
        freeaddrinfo(servinfo);
        std::cerr << "Talker: unable to create a socket" << std::endl;
        return 2;
    }

    long numbytes = 0;
    if (numbytes = sendto(sockfd, message.c_str(), message.size(), 0, connectedinfo->ai_addr,
                          connectedinfo->ai_addrlen);
        numbytes == -1) {
        perror("Talker: sendto");
        exit(1);
    }

    freeaddrinfo(servinfo);

    std::cout << "Talker sent " << numbytes << " bytes to " << hostname << std::endl;

    close(sockfd);

    return 0;
}

int main(int argc, char *argv[]) {
    std::cout << "Welcome to my setup" << std::endl;

    if (argc < 3) {
        std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server | "
                     "client> <hostname | required "
                     "for client> <message | required for udp client>"
                  << std::endl;
        return 1;
    }

    int rc = 0;
    if (argv[2] == SERVER) {
        if (argv[1] == TCP) {
            rc = server();
        } else if (argv[1] == UDP) {
            rc = listener();
        } else {
            std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server | "
                         "client> <hostname | required "
                         "for client> <message | required for udp client>"
                      << std::endl;
            return 1;
        }
    } else if (argv[2] == CLIENT) {
        if (argv[1] == TCP) {
            if (argc < 4) {
                std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server "
                             "| client> <hostname | required "
                             "for client> <message | required for udp client>"
                          << std::endl;
                return 1;
            }
            rc = client(argv[3]);
        } else if (argv[1] == UDP) {
            if (argc < 5) {
                std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server "
                             "| client> <hostname | required "
                             "for client> <message | required for udp client>"
                          << std::endl;
                return 1;
            }
            rc = talker(argv[3], argv[4]);
        } else {
            std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server | "
                         "client> <hostname | required "
                         "for client> <message | required for udp client>"
                      << std::endl;
            return 1;
        }
    } else {
        std::cerr << "Incorrect usage: ./net.tsk <networkType: tcp | udp> <appType: server | "
                     "client> <hostname | required "
                     "for client> <message | required for udp client>"
                  << std::endl;
        return 1;
    }
    return rc;
}