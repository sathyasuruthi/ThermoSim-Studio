#include "api/server.hpp"
#include "api/router.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

#ifdef _WIN32
constexpr HttpServer::SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;

void closeSocket(HttpServer::SocketHandle socketHandle) {
    if (socketHandle != INVALID_SOCKET_HANDLE) {
        closesocket(socketHandle);
    }
}

bool isSocketError(int result) {
    return result == SOCKET_ERROR;
}

std::string lastSocketError() {
    return std::to_string(WSAGetLastError());
}
#else
constexpr HttpServer::SocketHandle INVALID_SOCKET_HANDLE = -1;

void closeSocket(HttpServer::SocketHandle socketHandle) {
    if (socketHandle != INVALID_SOCKET_HANDLE) {
        close(socketHandle);
    }
}

bool isSocketError(int result) {
    return result < 0;
}

std::string lastSocketError() {
    return std::string(std::strerror(errno)) +
           " (" + std::to_string(errno) + ")";
}
#endif

struct PlatformSocketGuard {
    bool initialized = false;

    bool init() {
#ifdef _WIN32
        WSADATA wsaData{};
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "Winsock initialization failed.\n";
            return false;
        }
        initialized = true;
#else
        std::signal(SIGPIPE, SIG_IGN);
        initialized = true;
#endif
        return true;
    }

    ~PlatformSocketGuard() {
#ifdef _WIN32
        if (initialized) {
            WSACleanup();
        }
#endif
    }
};

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) {
        return "";
    }

    const auto last = value.find_last_not_of(" \t\r\n");

    return value.substr(first, last - first + 1);
}

std::string lower(std::string value) {
    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return value;
}

std::string statusText(int code) {
    switch (code) {
        case 200: return "200 OK";
        case 400: return "400 Bad Request";
        case 404: return "404 Not Found";
        case 405: return "405 Method Not Allowed";
        case 409: return "409 Conflict";
        case 413: return "413 Payload Too Large";
        default: return "500 Internal Server Error";
    }
}

}

HttpServer::HttpServer(
    unsigned short port,
    const std::string& bindAddress
)
    : port_(port),
      bindAddress_(bindAddress.empty() ? "127.0.0.1" : bindAddress) {
}

bool HttpServer::start() {
    PlatformSocketGuard socketGuard;

    if (!socketGuard.init()) {
        return false;
    }

    SocketHandle serverSocket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    if (serverSocket == INVALID_SOCKET_HANDLE) {
        std::cerr << "Socket creation failed: "
                  << lastSocketError() << '\n';
        return false;
    }

#ifndef _WIN32
    int reuseAddr = 1;
    if (setsockopt(
            serverSocket,
            SOL_SOCKET,
            SO_REUSEADDR,
            &reuseAddr,
            sizeof(reuseAddr)
        ) < 0) {
        std::cerr << "setsockopt(SO_REUSEADDR) failed: "
                  << lastSocketError() << '\n';
    }
#endif

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(port_);

    if (inet_pton(
            AF_INET,
            bindAddress_.c_str(),
            &address.sin_addr
        ) != 1) {
        std::cerr << "Invalid bind address: "
                  << bindAddress_ << '\n';
        closeSocket(serverSocket);
        return false;
    }

    if (isSocketError(bind(
            serverSocket,
            reinterpret_cast<sockaddr*>(&address),
            sizeof(address)
        ))) {

        std::cerr << "Bind failed: "
                  << lastSocketError() << '\n';

        closeSocket(serverSocket);
        return false;
    }

    if (isSocketError(listen(serverSocket, SOMAXCONN))) {
        std::cerr << "Listen failed: "
                  << lastSocketError() << '\n';

        closeSocket(serverSocket);
        return false;
    }

    std::cout << "\n====================================\n";
    std::cout << "       THERMOSIM STUDIO SERVER\n";
    std::cout << "====================================\n";
    std::cout << "Server: http://" << bindAddress_ << ":"
              << port_ << "/\n";
    std::cout << "Health: http://" << bindAddress_ << ":"
              << port_ << "/api/health\n";
    std::cout << "\nWaiting for requests..." << std::endl;

    while (true) {
        SocketHandle clientSocket = accept(
            serverSocket,
            nullptr,
            nullptr
        );

        if (clientSocket == INVALID_SOCKET_HANDLE) {
            continue;
        }

        handleClient(clientSocket);
        closeSocket(clientSocket);
    }

    closeSocket(serverSocket);
    return true;
}

void HttpServer::handleClient(SocketHandle clientSocket) {

    constexpr std::size_t MAX_REQUEST_SIZE =
        2 * 1024 * 1024;

    std::string request;
    char buffer[8192];

    std::size_t headerEnd = std::string::npos;
    std::size_t contentLength = 0;

    while (true) {
#ifdef _WIN32
        const int received = recv(
            clientSocket,
            buffer,
            static_cast<int>(sizeof(buffer)),
            0
        );

        if (received <= 0) {
            return;
        }
#else
        const ssize_t received = recv(
            clientSocket,
            buffer,
            sizeof(buffer),
            0
        );

        if (received < 0 && errno == EINTR) {
            continue;
        }

        if (received <= 0) {
            return;
        }
#endif

        request.append(buffer, static_cast<std::size_t>(received));

        if (request.size() > MAX_REQUEST_SIZE) {
            break;
        }

        if (headerEnd == std::string::npos) {
            headerEnd = request.find("\r\n\r\n");

            if (headerEnd != std::string::npos) {
                std::istringstream headers(
                    request.substr(0, headerEnd)
                );

                std::string line;
                std::getline(headers, line);

                while (std::getline(headers, line)) {
                    const auto separator = line.find(':');

                    if (separator == std::string::npos) {
                        continue;
                    }

                    const std::string key = lower(
                        trim(line.substr(0, separator))
                    );

                    if (key == "content-length") {
                        try {
                            const std::string value =
                                trim(line.substr(separator + 1));

                            std::size_t parsed = 0;

                            contentLength = std::stoull(
                                value, &parsed
                            );

                            if (parsed != value.size() ||
                                contentLength >
                                    MAX_REQUEST_SIZE - headerEnd - 4) {
                                contentLength =
                                    MAX_REQUEST_SIZE;
                            }
                        } catch (...) {
                            contentLength = MAX_REQUEST_SIZE;
                        }
                    }
                }
            }
        }

        if (headerEnd != std::string::npos &&
            request.size() >=
                headerEnd + 4 + contentLength) {
            break;
        }
    }

    HttpResponse apiResponse;

    if (request.size() > MAX_REQUEST_SIZE) {
        apiResponse = {
            413,
            R"({"success":false,"message":"Request too large."})"
        };
    } else if (headerEnd == std::string::npos) {
        apiResponse = {
            400,
            R"({"success":false,"message":"Invalid HTTP request."})"
        };
    } else {

        std::istringstream headers(
            request.substr(0, headerEnd)
        );

        HttpRequest httpRequest;

        headers >> httpRequest.method >> httpRequest.path;

        const std::size_t bodyStart = headerEnd + 4;

        httpRequest.body = request.substr(
            bodyStart,
            contentLength
        );

        if (httpRequest.method == "OPTIONS") {
            apiResponse = {200, ""};
        } else {
            ApiRouter router;
            apiResponse = router.handle(httpRequest);
        }
    }

    std::ostringstream response;

    response << "HTTP/1.1 "
             << statusText(apiResponse.statusCode)
             << "\r\n";

    response << "Content-Type: application/json; charset=utf-8\r\n";
    response << "Access-Control-Allow-Origin: *\r\n";
    response << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
    response << "Access-Control-Allow-Headers: Content-Type\r\n";
    response << "Content-Length: "
             << apiResponse.body.size() << "\r\n";
    response << "Connection: close\r\n";
    response << "\r\n";
    response << apiResponse.body;

    const std::string output = response.str();

    std::size_t totalSent = 0;

    while (totalSent < output.size()) {
#ifdef _WIN32
        const int sent = send(
            clientSocket,
            output.c_str() + totalSent,
            static_cast<int>(output.size() - totalSent),
            0
        );

        if (sent == SOCKET_ERROR || sent == 0) {
            break;
        }
#else
#ifdef MSG_NOSIGNAL
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif
        const ssize_t sent = send(
            clientSocket,
            output.c_str() + totalSent,
            output.size() - totalSent,
            sendFlags
        );

        if (sent < 0 && errno == EINTR) {
            continue;
        }

        if (sent <= 0) {
            break;
        }
#endif

        totalSent += static_cast<std::size_t>(sent);
    }

    std::cout << "Processed "
              << apiResponse.statusCode
              << " response." << std::endl;
}
