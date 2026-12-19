// =====================================================================
//  Israa Bus | إسراء باص — university transport system
//  Back end in C++17
// =====================================================================
#include "ib/cli/ConsoleMenu.h"
#include "ib/core/Logger.h"
#include "ib/core/RateLimiter.h"
#include "ib/core/Scheduler.h"
#include "ib/server/ApiServer.h"
#include "ib/services/AuthService.h"
#include "ib/services/ReportService.h"
#include "ib/services/TransportService.h"
#include "ib/storage/Database.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <io.h>
#define IB_ISATTY() _isatty(_fileno(stdin))
#else
#include <unistd.h>
#define IB_ISATTY() isatty(fileno(stdin))
#endif

namespace fs = std::filesystem;
using namespace ib;

struct Options {
    int port = 8080;
    std::string publicDir;
    bool console = true;
};

static Options parseArgs(int argc, char** argv) {
    Options o;
    if (const char* p = std::getenv("PORT")) o.port = std::atoi(p);   // cloud hosts (Render, Railway...) set PORT
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--no-console") o.console = false;
        else if (a == "--public" && i + 1 < argc) o.publicDir = argv[++i];
        else if (a == "--port" && i + 1 < argc) o.port = std::atoi(argv[++i]);
        else if (!a.empty() && std::isdigit(static_cast<unsigned char>(a[0]))) o.port = std::atoi(a.c_str());
    }
    return o;
}

static fs::path findPublicDir(const std::string& hint) {
    std::vector<fs::path> candidates = {"public", "../public", "../../public", "../../../public"};
    if (!hint.empty()) candidates.insert(candidates.begin(), hint);
    for (const auto& c : candidates)
        if (fs::exists(c / "index.html")) return fs::absolute(c);
    return {};
}

int main(int argc, char** argv) {
    Options opt = parseArgs(argc, argv);
    fs::path publicDir = findPublicDir(opt.publicDir);
    if (publicDir.empty()) {
        std::cerr << "Cannot find the 'public' folder. Run the server from the project folder.\n";
        return 1;
    }
    fs::path root = publicDir.parent_path();
    fs::path dataDir = root;                                          // DATA_DIR: keep data on a persistent disk
    if (const char* d = std::getenv("DATA_DIR")) { dataDir = d; fs::create_directories(dataDir); }

    Logger::instance().open(dataDir / "logs" / "israa_bus.log");

    // ---- object graph (dependency injection by reference)
    Database db(dataDir / "data.json");
    {
        auto lock = db.writeLock();
        db.load();
        if (db.applyAdminPasswordFromEnv()) db.save();   // the online admin password always wins
    }
    RateLimiter studentLimiter(/*maxHits*/ 40, /*window*/ 10 * 60 * 1000);  // per IP, 10 minutes
    AuthService auth(db);
    TransportService transport(db, studentLimiter);
    ReportService reports(db);
    ApiServer server(db, auth, transport, reports, publicDir);

    // ---- background thread: automatic departure after the waiting countdown
    int ticks = 0;
    Scheduler scheduler(std::chrono::milliseconds(1000), [&] {
        Ms now = timeutil::nowMs();
        auto lock = db.writeLock();
        if (transport.tick(now)) db.save();
        if (++ticks % 60 == 0) studentLimiter.cleanup(now);
    });
    scheduler.start();

    std::cout << "=============================================\n"
              << "  Israa Bus server is running\n"
              << "  Student page : http://localhost:" << opt.port << "/\n"
              << "  Driver page  : http://localhost:" << opt.port << "/driver.html\n"
              << "  Admin page   : http://localhost:" << opt.port << "/admin.html\n"
              << "  Data file    : " << db.file().string() << "\n"
              << "=============================================" << std::endl;
    Logger::instance().info("server starting on port ", opt.port);

    std::atomic<bool> listenFailed{false};
    std::thread httpThread([&] {
        if (!server.listen("0.0.0.0", opt.port)) {
            listenFailed = true;
            Logger::instance().error("failed to listen on port ", opt.port, " (is it already in use?)");
        }
    });

    if (opt.console && IB_ISATTY()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        if (!listenFailed) {
            ConsoleMenu menu(db, transport, reports, opt.port, [&] { server.stop(); });
            menu.run(std::cin, std::cout);
        }
        server.stop();
    }
    httpThread.join();
    scheduler.stop();
    {
        auto lock = db.writeLock();
        db.save();
    }
    Logger::instance().info("server stopped");
    return listenFailed ? 1 : 0;
}
