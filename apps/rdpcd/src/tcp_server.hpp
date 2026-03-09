#pragma once

#include <string>
#include <vector>

#include "daemon_app.hpp"
#include "session_service.hpp"

namespace rdpcd {

class TcpServer {
public:
    [[nodiscard]] int serve(const DaemonOptions& options, SessionService* service) const;

private:
    [[nodiscard]] static std::vector<std::string> decodeTokens(const std::string& payload);
    [[nodiscard]] static std::string startupMessage(const DaemonOptions& options);
};

}  // namespace rdpcd
