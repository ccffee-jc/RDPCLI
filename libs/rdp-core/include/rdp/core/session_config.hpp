#pragma once

#include <cstdint>
#include <string>

#include "rdp/core/session_types.hpp"

namespace rdp::core {

struct SessionConfig {
  std::string host;
  std::uint16_t port{3389};
  std::string username;
  std::string password;
  std::uint32_t desktopWidth{1280};
  std::uint32_t desktopHeight{720};
  bool enableClipboard{true};
  bool enableAudioPlayback{false};

  [[nodiscard]] Result<void> validate() const;
};

}  // namespace rdp::core
