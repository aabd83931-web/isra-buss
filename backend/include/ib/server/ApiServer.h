/// @file ApiServer.h
/// @brief HTTP server: serves the web pages and the JSON API (wraps cpp-httplib).
#pragma once
#include <filesystem>
#include <memory>
#include <string>

namespace ib {

class AuthService;
class Database;
class ReportService;
class TransportService;

class ApiServer {
public:
    ApiServer(Database& db, AuthService& auth, TransportService& transport, ReportService& reports,
              std::filesystem::path publicDir);
    ~ApiServer();

    bool listen(const std::string& host, int port);  ///< blocks until stop()
    void stop();

private:
    void registerRoutes();
    struct Impl;                    // PIMPL: hides httplib from the rest of the project
    std::unique_ptr<Impl> impl_;
};

} // namespace ib
