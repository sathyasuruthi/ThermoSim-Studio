#ifndef THERMOSIM_API_SERVER_HPP
#define THERMOSIM_API_SERVER_HPP

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#endif

class HttpServer {
public:
    explicit HttpServer(unsigned short port);

    bool start();

private:
    unsigned short port_;

#ifdef _WIN32
    void handleClient(SOCKET clientSocket);
#endif
};

#endif
