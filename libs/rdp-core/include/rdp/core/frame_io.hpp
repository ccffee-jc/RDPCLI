#pragma once

#include <string>

#include "rdp/core/session_types.hpp"

namespace rdp::core {

[[nodiscard]] Result<void> saveFrameAsPpm(const FrameInfo& frame, const std::string& outputPath);

}  // namespace rdp::core
