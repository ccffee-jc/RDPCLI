#pragma once

#include <string>
#include <vector>

#include "command_dispatcher.hpp"

namespace rdpctl {

class DaemonClient {
public:
    [[nodiscard]] DispatchResult send(const std::string& host, int port, const std::vector<std::string>& tokens) const;
};

}  // namespace rdpctl
