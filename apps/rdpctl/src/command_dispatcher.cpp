#include "command_dispatcher.hpp"

#include <cstdlib>

#include "daemon_client.hpp"

namespace rdpctl {

DispatchResult CommandDispatcher::dispatch(const std::vector<std::string>& args) const {
    if (args.size() <= 1) {
        return DispatchResult{.exit_code = 0, .payload = helpText()};
    }

    if (args[1] == "--help" || args[1] == "-h" || args[1] == "help") {
        return DispatchResult{.exit_code = 0, .payload = helpText()};
    }

    const std::string daemon_host = [&]() {
        const std::string value = findOption(args, "--daemon-host");
        return value.empty() ? std::string{"127.0.0.1"} : value;
    }();
    const int daemon_port = parseDaemonPort(findOption(args, "--daemon-port"));

    const auto forwarded = stripDaemonOptions(args);
    if (forwarded.empty()) {
        return DispatchResult{.exit_code = 1,
                              .payload = "{\"status\":\"error\",\"message\":\"missing command\"}"};
    }

    return dispatchViaDaemon(forwarded, daemon_host, daemon_port);
}

std::string CommandDispatcher::helpText() {
    return
        "rdpctl - command line client\n"
        "Usage:\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] daemon ping\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] daemon stop\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] session open --host <host> --user <user> [--port <port>]\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] session close --session <id>\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] session info --session <id>\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] capture --session <id> [--output <file>]\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] input key --session <id> --code <value>\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] input text --session <id> --value <text>\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] input mouse --session <id> --x <n> --y <n>\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] record start --session <id> [--output <file>]\n"
        "  rdpctl [--daemon-host <host>] [--daemon-port <port>] record stop --session <id>\n";
}

DispatchResult CommandDispatcher::dispatchViaDaemon(const std::vector<std::string>& tokens,
                                                    const std::string& daemon_host,
                                                    int daemon_port) const {
    DaemonClient client;
    return client.send(daemon_host, daemon_port, tokens);
}

std::vector<std::string> CommandDispatcher::stripDaemonOptions(const std::vector<std::string>& args) {
    std::vector<std::string> filtered;
    for (std::size_t index = 1; index < args.size(); ++index) {
        const std::string& token = args[index];
        if ((token == "--daemon-host" || token == "--daemon-port") && index + 1 < args.size()) {
            ++index;
            continue;
        }
        filtered.push_back(token);
    }
    return filtered;
}

std::string CommandDispatcher::findOption(const std::vector<std::string>& args, const std::string& name) {
    for (std::size_t index = 0; index + 1 < args.size(); ++index) {
        if (args[index] == name) {
            return args[index + 1];
        }
    }
    return {};
}

int CommandDispatcher::parseDaemonPort(const std::string& value) {
    if (value.empty()) {
        return 4721;
    }
    const long parsed = std::strtol(value.c_str(), nullptr, 10);
    if (parsed <= 0 || parsed > 65535) {
        return 4721;
    }
    return static_cast<int>(parsed);
}

}  // namespace rdpctl
