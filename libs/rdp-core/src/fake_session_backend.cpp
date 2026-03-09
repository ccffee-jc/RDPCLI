#include "session_backend.hpp"

#include <chrono>

namespace rdp::core {

namespace {

std::uint64_t nowMs() {
  const auto now = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now());
  return static_cast<std::uint64_t>(now.time_since_epoch().count());
}

class FakeSessionBackend final : public SessionBackend {
 public:
  Result<void> connect(const SessionConfig& config) override {
    config_ = config;
    frameCounter_ = 0;
    pointerX_ = static_cast<std::int32_t>(config.desktopWidth / 2U);
    pointerY_ = static_cast<std::int32_t>(config.desktopHeight / 2U);
    recording_ = false;
    return refreshFrame();
  }

  Result<void> disconnect() override {
    frame_ = {};
    return Result<void>::success();
  }

  Result<FrameInfo> captureFrame() override {
    if (frame_.empty()) {
      return Result<FrameInfo>::failure(ErrorCode::kNotConnected, "backend frame is unavailable");
    }
    return Result<FrameInfo>::success(frame_);
  }

  Result<void> sendKey(const KeyInput& input) override {
    if (input.scanCode == 0) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "scanCode is required");
    }
    lastKeyCode_ = input.scanCode;
    return refreshFrame();
  }

  Result<void> sendText(const std::string& text) override {
    if (text.empty()) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "text is required");
    }
    lastKeyCode_ = static_cast<std::uint32_t>(text.back());
    return refreshFrame();
  }

  Result<void> sendPointer(const PointerInput& input) override {
    if (input.x < 0 || input.y < 0) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "pointer coordinates must be non-negative");
    }
    pointerX_ = input.x;
    pointerY_ = input.y;
    return refreshFrame();
  }

  Result<void> startRecording(const RecordingOptions& options) override {
    if (options.outputPath.empty()) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "recording outputPath is required");
    }
    recording_ = true;
    return Result<void>::success();
  }

  Result<void> stopRecording() override {
    if (!recording_) {
      return Result<void>::failure(ErrorCode::kInvalidState, "recording is not active");
    }
    recording_ = false;
    return Result<void>::success();
  }

  Result<bool> tick() override {
    const auto result = refreshFrame();
    if (!result.ok()) {
      return Result<bool>::failure(result.error.code, result.error.message);
    }
    return Result<bool>::success(true);
  }

  [[nodiscard]] SessionCapabilities capabilities() const override {
    SessionCapabilities caps;
    caps.supportsScreenCapture = true;
    caps.supportsKeyInput = true;
    caps.supportsPointerInput = true;
    caps.supportsRecording = true;
    caps.usesNativeRdpBackend = false;
    return caps;
  }

 private:
  Result<void> refreshFrame() {
    if (!config_.has_value()) {
      return Result<void>::failure(ErrorCode::kInvalidState, "backend is not connected");
    }

    FrameInfo nextFrame;
    nextFrame.width = config_->desktopWidth;
    nextFrame.height = config_->desktopHeight;
    nextFrame.stride = config_->desktopWidth * 4U;
    nextFrame.timestampMs = nowMs();
    nextFrame.pixels.resize(static_cast<std::size_t>(nextFrame.stride) * nextFrame.height, 0);

    const std::uint8_t frameSeed = static_cast<std::uint8_t>((frameCounter_ * 7U) % 255U);
    const std::uint8_t keySeed = static_cast<std::uint8_t>(lastKeyCode_ % 255U);

    for (std::uint32_t y = 0; y < nextFrame.height; ++y) {
      for (std::uint32_t x = 0; x < nextFrame.width; ++x) {
        const std::size_t offset = static_cast<std::size_t>(y) * nextFrame.stride +
                                   static_cast<std::size_t>(x) * 4U;
        const bool pointerMarker = (x >= static_cast<std::uint32_t>(pointerX_ >= 0 ? pointerX_ : 0) &&
                                    x < static_cast<std::uint32_t>(pointerX_ >= 0 ? pointerX_ : 0) + 8U &&
                                    y >= static_cast<std::uint32_t>(pointerY_ >= 0 ? pointerY_ : 0) &&
                                    y < static_cast<std::uint32_t>(pointerY_ >= 0 ? pointerY_ : 0) + 8U);

        nextFrame.pixels[offset + 0] = static_cast<std::uint8_t>((x + frameSeed) % 255U);
        nextFrame.pixels[offset + 1] = static_cast<std::uint8_t>((y + keySeed) % 255U);
        nextFrame.pixels[offset + 2] = pointerMarker ? 0xff : static_cast<std::uint8_t>((x + y + 64U) % 255U);
        nextFrame.pixels[offset + 3] = 0xff;
      }
    }

    frame_ = std::move(nextFrame);
    ++frameCounter_;
    return Result<void>::success();
  }

  std::optional<SessionConfig> config_;
  FrameInfo frame_{};
  std::uint32_t frameCounter_{0};
  std::uint32_t lastKeyCode_{0};
  std::int32_t pointerX_{0};
  std::int32_t pointerY_{0};
  bool recording_{false};
};

}  // namespace

std::unique_ptr<SessionBackend> createFakeSessionBackend() {
  return std::make_unique<FakeSessionBackend>();
}

}  // namespace rdp::core
