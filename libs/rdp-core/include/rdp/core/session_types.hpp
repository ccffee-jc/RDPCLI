#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace rdp::core {

enum class ErrorCode {
  kOk = 0,
  kInvalidState,
  kInvalidArgument,
  kNotConnected,
  kAlreadyConnected,
  kUnsupported,
  kIoFailure,
};

struct Error {
  ErrorCode code{ErrorCode::kOk};
  std::string message;

  [[nodiscard]] bool ok() const noexcept { return code == ErrorCode::kOk; }
};

template <typename T>
struct Result {
  T value{};
  Error error{};

  [[nodiscard]] bool ok() const noexcept { return error.ok(); }

  static Result<T> success(T result) {
    return Result<T>{.value = std::move(result), .error = {}};
  }

  static Result<T> failure(ErrorCode code, std::string message) {
    return Result<T>{.value = {}, .error = {.code = code, .message = std::move(message)}};
  }
};

template <>
struct Result<void> {
  Error error{};

  [[nodiscard]] bool ok() const noexcept { return error.ok(); }

  static Result<void> success() { return Result<void>{.error = {}}; }

  static Result<void> failure(ErrorCode code, std::string message) {
    return Result<void>{.error = {.code = code, .message = std::move(message)}};
  }
};

enum class SessionState {
  kIdle = 0,
  kConnecting,
  kConnected,
  kRecording,
  kClosed,
};

struct SessionCapabilities {
  bool supportsScreenCapture{true};
  bool supportsKeyInput{true};
  bool supportsPointerInput{true};
  bool supportsRecording{true};
  bool usesNativeRdpBackend{false};
};

struct FrameInfo {
  std::uint32_t width{0};
  std::uint32_t height{0};
  std::uint32_t stride{0};
  std::uint64_t timestampMs{0};
  std::vector<std::uint8_t> pixels;

  [[nodiscard]] bool empty() const noexcept {
    return width == 0 || height == 0 || pixels.empty();
  }
};

struct KeyInput {
  std::uint32_t scanCode{0};
  bool pressed{true};
  bool extended{false};
};

struct PointerInput {
  std::int32_t x{0};
  std::int32_t y{0};
  std::uint32_t buttonMask{0};
  bool pressed{false};
};

struct RecordingOptions {
  std::string outputPath;
  std::uint32_t frameRate{15};
};

enum class SessionEventType {
  kStateChanged = 0,
  kFrameUpdated,
  kInputDispatched,
  kRecordingChanged,
};

struct SessionEvent {
  SessionEventType type{SessionEventType::kStateChanged};
  SessionState state{SessionState::kIdle};
  std::uint64_t timestampMs{0};
  std::string message;
};

struct InputStats {
  std::uint64_t keyEvents{0};
  std::uint64_t pointerEvents{0};
};

struct SessionSnapshot {
  SessionState state{SessionState::kIdle};
  bool usesNativeBackend{false};
  bool recording{false};
  std::uint64_t frameUpdateCount{0};
  std::uint64_t lastFrameTimestampMs{0};
  std::uint32_t width{0};
  std::uint32_t height{0};
  InputStats inputStats{};
};

}  // namespace rdp::core
