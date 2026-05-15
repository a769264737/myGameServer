#include "auth/mongo_auth_store.h"
#include "common/logger.h"
#include "net/network_server.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

int main(int argc, char** argv) {
    const std::string bind_ip = "0.0.0.0";
    const std::string mongo_uri = "mongodb://127.0.0.1:27017";
    const std::string mongo_db = "game";
    uint16_t bind_port = 5000;
    if (argc > 1) {
        bind_port = static_cast<uint16_t>(std::atoi(argv[1]));
    }

    if (!Logger::Instance().Init("server.log")) {
        std::cerr << "logger init failed" << std::endl;
        return 1;
    }

    std::shared_ptr<MongoAuthStore> auth_store(
        new MongoAuthStore(mongo_uri, mongo_db));
    std::string mongo_err;
    if (!auth_store->Init(&mongo_err)) {
        Logger::Instance().Error("mongo init failed: " + mongo_err);
        return 3;
    }

    NetworkServer server(auth_store);
    if (!server.Start(bind_ip, bind_port)) {
        Logger::Instance().Error("server start failed");
        return 2;
    }

    Logger::Instance().Info("server started, press ENTER to stop");
    std::string line;
    std::getline(std::cin, line);
    server.Stop();
    Logger::Instance().Info("server stopped");
    return 0;
}
