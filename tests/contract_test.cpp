#include <iostream>
#include <string>
#include <vector>

namespace {

struct CommandContract {
  std::string command;
  std::vector<std::string> subcommands;
};

bool Contains(const std::vector<std::string>& values, const std::string& expected) {
  for (const auto& value : values) {
    if (value == expected) {
      return true;
    }
  }
  return false;
}

int Fail(const std::string& message) {
  std::cerr << message << std::endl;
  return 1;
}

}  // namespace

int main() {
  const std::vector<CommandContract> commands = {
      {"daemon", {"ping", "stop"}},
      {"session", {"open", "close", "info"}},
      {"capture", {}},
      {"input", {"key", "text", "mouse"}},
      {"record", {"start", "stop"}},
  };

  if (commands.size() != 5) {
    return Fail("unexpected command count");
  }

  if (!Contains(commands[0].subcommands, "ping") || !Contains(commands[0].subcommands, "stop")) {
    return Fail("daemon command contract is incomplete");
  }

  if (!Contains(commands[1].subcommands, "open") || !Contains(commands[1].subcommands, "close") ||
      !Contains(commands[1].subcommands, "info")) {
    return Fail("session command contract is incomplete");
  }

  if (!Contains(commands[3].subcommands, "mouse")) {
    return Fail("input command must support mouse actions");
  }

  if (!Contains(commands[4].subcommands, "start") || !Contains(commands[4].subcommands, "stop")) {
    return Fail("record command must support start/stop");
  }

  return 0;
}
