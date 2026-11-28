#ifndef THERMOSIM_API_SERVER_HPP
#define THERMOSIM_API_SERVER_HPP

#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#endif

class HttpServer {
public:
#ifdef _WIN32
    using SocketHandle = SOCKET;
#else
    using SocketHandle = int;
#endif

    explicit HttpServer(
        unsigned short port,
        const std::string& bindAddress = "127.0.0.1"
    );

    bool start();

private:
    unsigned short port_;
    std::string bindAddress_;

    void handleClient(SocketHandle clientSocket);
};

#endif
