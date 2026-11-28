#include "api/server.hpp"

#include <iostream>

int main() {

    std::cout << "Starting ThermoSim Studio Backend...\n";

    HttpServer server(8780);

    if (!server.start()) {
        std::cerr << "Backend startup failed.\n";
        return 1;
    }

    return 0;
}
