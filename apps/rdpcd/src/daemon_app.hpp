#pragma once

#include <optional>
#include <string>
#include <vector>

namespace rdpcd {

struct DaemonOptions {
    std::string host{"127.0.0.1"};
    int port{4721};
    std::string config_path{"rdpcd.json"};
    bool verbose{false};
};

struct ParseResult {
    bool ok{true};
    bool show_help{false};
    std::optional<DaemonOptions> options;
    std::string error_message;
};

class DaemonApp {
public:
    DaemonApp() = default;

    [[nodiscard]] ParseResult parseArguments(const std::vector<std::string>& args) const;
    [[nodiscard]] int run(const DaemonOptions& options) const;
    [[nodiscard]] static std::string helpText();

private:
    [[nodiscard]] static bool parsePort(const std::string& value, int* port);
};

}  // namespace rdpcd
