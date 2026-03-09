#include "rdp/core/frame_io.hpp"

#include <fstream>

namespace rdp::core {

Result<void> saveFrameAsPpm(const FrameInfo& frame, const std::string& outputPath) {
  if (frame.empty()) {
    return Result<void>::failure(ErrorCode::kInvalidArgument, "frame is empty");
  }

  if (outputPath.empty()) {
    return Result<void>::failure(ErrorCode::kInvalidArgument, "outputPath is required");
  }

  std::ofstream output(outputPath, std::ios::binary);
  if (!output.is_open()) {
    return Result<void>::failure(ErrorCode::kIoFailure, "failed to open output file");
  }

  output << "P6\n" << frame.width << ' ' << frame.height << "\n255\n";

  for (std::uint32_t y = 0; y < frame.height; ++y) {
    const std::size_t row_offset = static_cast<std::size_t>(y) * frame.stride;
    for (std::uint32_t x = 0; x < frame.width; ++x) {
      const std::size_t offset = row_offset + static_cast<std::size_t>(x) * 4;
      const char rgb[3] = {
          static_cast<char>(frame.pixels[offset + 2]),
          static_cast<char>(frame.pixels[offset + 1]),
          static_cast<char>(frame.pixels[offset + 0]),
      };
      output.write(rgb, sizeof(rgb));
    }
  }

  if (!output.good()) {
    return Result<void>::failure(ErrorCode::kIoFailure, "failed to write frame data");
  }

  return Result<void>::success();
}

}  // namespace rdp::core
