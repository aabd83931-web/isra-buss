#include "ib/server/ApiServer.h"

#include "../../third_party/httplib.h"
#include "ib/core/Errors.h"
#include "ib/core/Json.h"
#include "ib/core/Logger.h"
#include "ib/core/StringUtils.h"
#include "ib/services/AuthService.h"
#include "ib/services/ReportService.h"
#include "ib/services/TransportService.h"
#include "ib/storage/Database.h"

#include <atomic>
#include <cstdlib>

namespace ib {

using httplib::Request;
using httplib::Response;

struct ApiServer::Impl {
    Database& db;
    AuthService& auth;
    TransportService& transport;
    ReportService& reports;
    std::filesystem::path publicDir;
    httplib::Server server;
    std::atomic<bool> stopped{false};

    // ---------------- helpers
    static void sendJson(Response& res, const json& j, int status = 200) {
        res.status = status;
        res.set_header("Cache-Control", "no-store");
        res.set_content(j.dump(-1, ' ', false, json::error_handler_t::replace), "application/json; charset=utf-8");
    }
    static json body(const Request& req) {
        json j = json::parse(req.body, nullptr, false);
        return (j.is_discarded() || !j.is_object()) ? json::object() : j;
    }
    static int id(const Request& req) { return std::stoi(req.matches[1].str()); }
    static std::string authHeader(const Request& req) { return req.get_header_value("Authorization"); }

    /// Real student IP. Behind a tunnel or cloud proxy every request comes from the proxy,
    /// so the forwarded headers are trusted only from localhost or when TRUST_PROXY=1.
    static std::string clientIp(const Request& req) {
        static const bool trustAll = [] { const char* v = std::getenv("TRUST_PROXY"); return v && std::string(v) == "1"; }();
        const std::string& peer = req.remote_addr;
        bool local = peer == "127.0.0.1" || peer == "::1" || peer == "::ffff:127.0.0.1";
        if (!trustAll && !local) return peer;
        std::string ip = req.get_header_value("CF-Connecting-IP");
        if (ip.empty()) {
            ip = req.get_header_value("X-Forwarded-For");
            ip = ip.substr(0, ip.find(','));      // first entry = the original client
        }
        ip = trim(ip);
        return ip.empty() ? peer : ip;
    }

    /// Runs `fn` under the write lock, then trims history and saves the data file.
    template <typename Fn> void mutate(Fn&& fn) {
        auto lock = db.writeLock();
        fn();
        db.trimHistory();
        db.save();
    }

    Driver& currentDriver(const Request& req) {
        User& u = auth.require(authHeader(req), Permission::DriveTrips);
        return dynamic_cast<Driver&>(u);   // safe: only a Driver has DriveTrips
    }
};

ApiServer::ApiServer(Database& db, AuthService& auth, TransportService& transport, ReportService& reports,
                     std::filesystem::path publicDir)
    : impl_(new Impl{db, auth, transport, reports, std::move(publicDir), {}}) {
    registerRoutes();
}

ApiServer::~ApiServer() = default;

bool ApiServer::listen(const std::string& host, int port) { return impl_->server.listen(host, port); }
void ApiServer::stop() {
    // stop() can be reached twice (console menu + end of main): only the first call may close the socket
    if (impl_->stopped.exchange(true)) return;
    impl_->server.stop();
}

void ApiServer::registerRoutes() {
    Impl& s = *impl_;
    auto& srv = s.server;
    auto now = [] { return timeutil::nowMs(); };

    srv.set_mount_point("/", s.publicDir.string());
    srv.set_file_extension_and_mimetype_mapping("webmanifest", "application/manifest+json");

    // one place that turns exceptions into HTTP answers (polymorphism: e.httpStatus())
    srv.set_exception_handler([](const Request& req, Response& res, std::exception_ptr ep) {
        try {
            std::rethrow_exception(ep);
        } catch (const AppError& e) {
            if (e.httpStatus() >= 500) Logger::instance().error(req.path, ": ", e.what());
            Impl::sendJson(res, {{"error", e.what()}, {"kind", e.kind()}}, e.httpStatus());
        } catch (const json::exception& e) {
            Impl::sendJson(res, {{"error", "بيانات غير صالحة"}}, 400);
        } catch (const std::exception& e) {
            Logger::instance().error(req.path, ": ", e.what());
            Impl::sendJson(res, {{"error", "خطأ في الخادم"}}, 500);
        } catch (...) {
            Impl::sendJson(res, {{"error", "خطأ في الخادم"}}, 500);
        }
    });

    // ===================================================== public
    srv.Get("/api/health", [&s, now](const Request&, Response& res) {
        auto lock = s.db.readLock();
        Impl::sendJson(res, {{"ok", true}, {"name", "Israa Bus"}, {"version", "3.0"}, {"serverNow", now()},
                             {"lines", s.db.areas.size()}, {"buses", s.db.buses.size()}});
    });

    srv.Get("/api/areas", [&s, now](const Request&, Response& res) {
        auto lock = s.db.readLock();
        Impl::sendJson(res, s.transport.listAreas(now()));
    });

    srv.Get("/api/student/status", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        int areaId = req.has_param("areaId") ? std::atoi(req.get_param_value("areaId").c_str()) : 0;
        Impl::sendJson(res, s.transport.studentStatus(req.get_param_value("device"), areaId, now()));
    });

    srv.Post("/api/student/request", [&s, now](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            Impl::sendJson(res, s.transport.requestBus(b.value("device", ""), b.value("areaId", 0), Impl::clientIp(req), now()));
        });
    });

    srv.Post("/api/student/cancel", [&s, now](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] { Impl::sendJson(res, s.transport.cancelRequest(b.value("device", ""), b.value("areaId", 0), now())); });
    });

    // ===================================================== auth
    srv.Post("/api/login", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        auto lock = s.db.readLock();
        auto r = s.auth.login(b.value("username", ""), b.value("password", ""), b.value("role", ""));
        Impl::sendJson(res, {{"token", r.token}, {"role", r.user->roleKey()}, {"name", r.user->name()},
                             {"user", r.user->publicJson()}});
    });

    srv.Post("/api/logout", [&s](const Request& req, Response& res) {
        s.auth.logout(Impl::authHeader(req));
        Impl::sendJson(res, {{"ok", true}});
    });

    // ===================================================== admin
    srv.Get("/api/admin/overview", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        s.auth.require(Impl::authHeader(req), Permission::Dispatch);
        Impl::sendJson(res, s.transport.overview(now()));
    });

    srv.Get("/api/admin/activity", [&s](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        s.auth.require(Impl::authHeader(req), Permission::ViewReports);
        Impl::sendJson(res, s.transport.activity(200));
    });

    srv.Get("/api/admin/live", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        s.auth.require(Impl::authHeader(req), Permission::Dispatch);
        Impl::sendJson(res, s.transport.liveMap(now()));
    });

    srv.Get("/api/admin/reports", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        s.auth.require(Impl::authHeader(req), Permission::ViewReports);
        auto [from, to] = ReportService::rangeFor(req.get_param_value("range"), now());
        Impl::sendJson(res, s.reports.report(from, to));
    });

    srv.Get("/api/admin/reports/export.csv", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        s.auth.require(Impl::authHeader(req), Permission::ViewReports);
        auto [from, to] = ReportService::rangeFor(req.get_param_value("range"), now());
        res.set_header("Content-Disposition", "attachment; filename=\"israa-bus-report.csv\"");
        res.set_content(s.reports.exportCsv(from, to), "text/csv; charset=utf-8");
    });

    // ---- lines
    srv.Post("/api/admin/areas", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageLines);
            Impl::sendJson(res, s.transport.addArea(b, u).toJson(), 201);
        });
    });
    srv.Put(R"(/api/admin/areas/(\d+))", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageLines);
            Impl::sendJson(res, s.transport.updateArea(Impl::id(req), b, u).toJson());
        });
    });
    srv.Delete(R"(/api/admin/areas/(\d+))", [&s](const Request& req, Response& res) {
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageLines);
            s.transport.deleteArea(Impl::id(req), u);
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    // ---- buses
    srv.Post("/api/admin/buses", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageBuses);
            Impl::sendJson(res, s.transport.addBus(b, u).toJson(), 201);
        });
    });
    srv.Put(R"(/api/admin/buses/(\d+))", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageBuses);
            Impl::sendJson(res, s.transport.updateBus(Impl::id(req), b, u).toJson());
        });
    });
    srv.Delete(R"(/api/admin/buses/(\d+))", [&s](const Request& req, Response& res) {
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageBuses);
            s.transport.deleteBus(Impl::id(req), u);
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    // ---- drivers
    srv.Post("/api/admin/drivers", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageDrivers);
            Impl::sendJson(res, s.transport.addDriver(b, u).publicJson(), 201);
        });
    });
    srv.Put(R"(/api/admin/drivers/(\d+))", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageDrivers);
            Impl::sendJson(res, s.transport.updateDriver(Impl::id(req), b, u).publicJson());
        });
    });
    srv.Delete(R"(/api/admin/drivers/(\d+))", [&s](const Request& req, Response& res) {
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageDrivers);
            int driverId = Impl::id(req);
            s.transport.deleteDriver(driverId, u);
            s.auth.dropSessionsOf(driverId);
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    // ---- trips
    srv.Post("/api/admin/dispatch", [&s, now](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::Dispatch);
            Impl::sendJson(res, s.transport.dispatch(b.value("areaId", 0), b.value("busId", 0), u, now()).view(now()), 201);
        });
    });
    srv.Post(R"(/api/admin/trips/(\d+)/cancel)", [&s, now](const Request& req, Response& res) {
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::Dispatch);
            s.transport.cancelTrip(Impl::id(req), u, now());
            Impl::sendJson(res, {{"ok", true}});
        });
    });
    srv.Post(R"(/api/admin/trips/(\d+)/finish)", [&s, now](const Request& req, Response& res) {
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::Dispatch);
            s.transport.finishTrip(Impl::id(req), u, now());
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    srv.Post("/api/admin/settings", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.require(Impl::authHeader(req), Permission::ManageLines);
            s.transport.updateSettings(b, u);
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    srv.Post("/api/admin/password", [&s](const Request& req, Response& res) {
        json b = Impl::body(req);
        s.mutate([&] {
            User& u = s.auth.authenticate(Impl::authHeader(req));
            s.transport.changePassword(u, b.value("current", ""), b.value("newPassword", ""));
            Impl::sendJson(res, {{"ok", true}});
        });
    });

    // ===================================================== driver
    srv.Get("/api/driver/me", [&s, now](const Request& req, Response& res) {
        auto lock = s.db.readLock();
        Impl::sendJson(res, s.transport.driverDashboard(s.currentDriver(req), now()));
    });

    for (const std::string action : {"start", "arrive", "complete"}) {
        srv.Post(R"(/api/driver/trips/(\d+)/)" + action, [&s, now, action](const Request& req, Response& res) {
            s.mutate([&] {
                Driver& d = s.currentDriver(req);
                Impl::sendJson(res, s.transport.driverAction(d, Impl::id(req), action, now()).view(now()));
            });
        });
    }

    srv.Post(R"(/api/driver/trips/(\d+)/location)", [&s, now](const Request& req, Response& res) {
        json b = Impl::body(req);
        if (!b.contains("lat") || !b.contains("lng") || !b["lat"].is_number() || !b["lng"].is_number())
            throw ValidationError("الإحداثيات مطلوبة");
        s.mutate([&] {
            Driver& d = s.currentDriver(req);
            s.transport.updateLocation(d, Impl::id(req), b["lat"].get<double>(), b["lng"].get<double>(), now());
            Impl::sendJson(res, {{"ok", true}});
        });
    });
}

} // namespace ib
