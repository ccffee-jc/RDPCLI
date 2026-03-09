#include "command_dispatcher.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::vector<std::string> args;
    args.reserve(static_cast<std::size_t>(argc));
    for (int index = 0; index < argc; ++index) {
        args.emplace_back(argv[index]);
    }

    const rdpctl::CommandDispatcher dispatcher;
    const rdpctl::DispatchResult result = dispatcher.dispatch(args);
    if (result.exit_code == 0) {
        std::cout << result.payload << std::endl;
    } else {
        std::cerr << result.payload << std::endl;
    }
    return result.exit_code;
}
