#include "daemon_app.hpp"

#include <cstdlib>
#include <iostream>

#include "session_service.hpp"
#include "tcp_server.hpp"

namespace rdpcd {

namespace {

constexpr int kMinPort = 1;
constexpr int kMaxPort = 65535;

}  // namespace

ParseResult DaemonApp::parseArguments(const std::vector<std::string>& args) const {
    DaemonOptions options;

    for (std::size_t index = 1; index < args.size(); ++index) {
        const std::string& token = args[index];

        if (token == "--help" || token == "-h") {
            return ParseResult{.ok = true, .show_help = true, .options = std::nullopt, .error_message = {}};
        }

        if (token == "--verbose") {
            options.verbose = true;
            continue;
        }

        if ((token == "--host" || token == "--port" || token == "--config") && index + 1 >= args.size()) {
            return ParseResult{.ok = false, .show_help = false, .options = std::nullopt, .error_message = "missing value for " + token};
        }

        if (token == "--host") {
            options.host = args[++index];
            continue;
        }

        if (token == "--config") {
            options.config_path = args[++index];
            continue;
        }

        if (token == "--port") {
            int parsed_port = 0;
            if (!parsePort(args[++index], &parsed_port)) {
                return ParseResult{.ok = false, .show_help = false, .options = std::nullopt, .error_message = "invalid port"};
            }
            options.port = parsed_port;
            continue;
        }

        return ParseResult{.ok = false, .show_help = false, .options = std::nullopt, .error_message = "unknown argument: " + token};
    }

    return ParseResult{.ok = true, .show_help = false, .options = options, .error_message = {}};
}

int DaemonApp::run(const DaemonOptions& options) const {
    SessionService service;
    TcpServer server;
    return server.serve(options, &service);
}

std::string DaemonApp::helpText() {
    return
        "rdpcd - local daemon\n"
        "Usage:\n"
        "  rdpcd [--host <host>] [--port <port>] [--config <path>] [--verbose]\n";
}

bool DaemonApp::parsePort(const std::string& value, int* port) {
    char* end = nullptr;
    const long parsed = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0') {
        return false;
    }
    if (parsed < kMinPort || parsed > kMaxPort) {
        return false;
    }
    *port = static_cast<int>(parsed);
    return true;
}

}  // namespace rdpcd
