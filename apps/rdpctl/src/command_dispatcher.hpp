#pragma once

#include <string>
#include <vector>

namespace rdpctl {

struct DispatchResult {
    int exit_code{0};
    std::string payload;
};

class CommandDispatcher {
public:
    [[nodiscard]] DispatchResult dispatch(const std::vector<std::string>& args) const;
    [[nodiscard]] static std::string helpText();

private:
    [[nodiscard]] DispatchResult dispatchViaDaemon(const std::vector<std::string>& tokens,
                                                   const std::string& daemon_host,
                                                   int daemon_port) const;
    [[nodiscard]] static std::vector<std::string> stripDaemonOptions(const std::vector<std::string>& args);
    [[nodiscard]] static std::string findOption(const std::vector<std::string>& args, const std::string& name);
    [[nodiscard]] static int parseDaemonPort(const std::string& value);
};

}  // namespace rdpctl
