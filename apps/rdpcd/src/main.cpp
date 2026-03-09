#include "daemon_app.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    for (int index = 0; index < argc; ++index) {
        args.emplace_back(argv[index]);
    }

    const rdpcd::DaemonApp app;
    const rdpcd::ParseResult result = app.parseArguments(args);
    if (!result.ok) {
        std::cerr << "{\"status\":\"error\",\"message\":\"" << result.error_message << "\"}" << std::endl;
        return 1;
    }
    if (result.show_help) {
        std::cout << rdpcd::DaemonApp::helpText();
        return 0;
    }
    return app.run(*result.options);
}
