#include "api/server.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

unsigned short resolvePort() {
    constexpr unsigned short DEFAULT_PORT = 8780;
    const char* portEnv = std::getenv("PORT");

    if (portEnv == nullptr || *portEnv == '\0') {
        return DEFAULT_PORT;
    }

    const std::string portStr(portEnv);

    const bool allDigits = std::all_of(
        portStr.begin(),
        portStr.end(),
        [](unsigned char c) {
            return std::isdigit(c) != 0;
        }
    );

    if (!allDigits) {
        std::cerr << "Invalid PORT environment variable '" << portStr
                  << "'. Falling back to " << DEFAULT_PORT << ".\n";
        return DEFAULT_PORT;
    }

    try {
        std::size_t parsed = 0;
        const unsigned long portVal = std::stoul(portStr, &parsed, 10);

        if (parsed != portStr.size() || portVal == 0 || portVal > 65535) {
            std::cerr << "Invalid PORT environment variable '" << portStr
                      << "'. Falling back to " << DEFAULT_PORT << ".\n";
            return DEFAULT_PORT;
        }

        return static_cast<unsigned short>(portVal);
    } catch (...) {
        std::cerr << "Invalid PORT environment variable '" << portStr
                  << "'. Falling back to " << DEFAULT_PORT << ".\n";
        return DEFAULT_PORT;
    }
}

std::string resolveBindAddress() {
    const char* bindEnv = std::getenv("BIND_ADDRESS");
    if (bindEnv != nullptr && *bindEnv != '\0') {
        return std::string(bindEnv);
    }

#ifdef _WIN32
    return "127.0.0.1";
#else
    return "0.0.0.0";
#endif
}

}

int main() {

    std::cout << "Starting ThermoSim Studio Backend...\n";

    const unsigned short port = resolvePort();
    const std::string bindAddress = resolveBindAddress();

    HttpServer server(port, bindAddress);

    if (!server.start()) {
        std::cerr << "Backend startup failed.\n";
        return 1;
    }

    return 0;
}
