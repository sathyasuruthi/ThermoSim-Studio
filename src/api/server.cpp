#include "api/server.hpp"
#include "api/router.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <ws2tcpip.h>
#endif

namespace {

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

HttpServer::HttpServer(unsigned short port)
    : port_(port) {
}

bool HttpServer::start() {

#ifdef _WIN32

    WSADATA wsaData{};

    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "Winsock initialization failed.\n";
        return false;
    }

    SOCKET serverSocket = socket(
        AF_INET,
        SOCK_STREAM,
        IPPROTO_TCP
    );

    if (serverSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed.\n";
        WSACleanup();
        return false;
    }

    sockaddr_in address{};

    address.sin_family = AF_INET;
    address.sin_port = htons(port_);

    inet_pton(
        AF_INET,
        "127.0.0.1",
        &address.sin_addr
    );

    if (bind(
        serverSocket,
        reinterpret_cast<sockaddr*>(&address),
        sizeof(address)
    ) == SOCKET_ERROR) {

        std::cerr << "Bind failed: "
                  << WSAGetLastError() << '\n';

        closesocket(serverSocket);
        WSACleanup();

        return false;
    }

    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed.\n";

        closesocket(serverSocket);
        WSACleanup();

        return false;
    }

    std::cout << "\n====================================\n";
    std::cout << "       THERMOSIM STUDIO SERVER\n";
    std::cout << "====================================\n";
    std::cout << "Server: http://127.0.0.1:"
              << port_ << "/\n";
    std::cout << "Health: http://127.0.0.1:"
              << port_ << "/api/health\n";
    std::cout << "\nWaiting for requests...\n";

    while (true) {
        SOCKET clientSocket = accept(
            serverSocket,
            nullptr,
            nullptr
        );

        if (clientSocket == INVALID_SOCKET) {
            continue;
        }

        handleClient(clientSocket);
        closesocket(clientSocket);
    }

    closesocket(serverSocket);
    WSACleanup();

    return true;

#else

    std::cerr << "This backend currently supports Windows only.\n";
    return false;

#endif
}

#ifdef _WIN32

void HttpServer::handleClient(SOCKET clientSocket) {

    constexpr std::size_t MAX_REQUEST_SIZE =
        2 * 1024 * 1024;

    std::string request;
    char buffer[8192];

    std::size_t headerEnd = std::string::npos;
    std::size_t contentLength = 0;

    while (true) {
        const int received = recv(
            clientSocket,
            buffer,
            sizeof(buffer),
            0
        );

        if (received <= 0) {
            return;
        }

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
        const int sent = send(
            clientSocket,
            output.c_str() + totalSent,
            static_cast<int>(output.size() - totalSent),
            0
        );

        if (sent == SOCKET_ERROR || sent == 0) {
            break;
        }

        totalSent += static_cast<std::size_t>(sent);
    }

    std::cout << "Processed "
              << apiResponse.statusCode
              << " response.\n";
}

#endif
