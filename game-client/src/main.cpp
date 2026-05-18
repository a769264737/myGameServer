#include "app/game_app.h"

#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    uint16_t port = 5000;
    std::string account = "test";
    std::string password = "123456";

    if (argc > 1) {
        host = argv[1];
    }
    if (argc > 2) {
        port = static_cast<uint16_t>(std::atoi(argv[2]));
    }
    if (argc > 3) {
        account = argv[3];
    }
    if (argc > 4) {
        password = argv[4];
    }

    mmo::app::GameApp app;
    return app.Run(host, port, account, password);
}
