#include "rdp/core/session.hpp"

#include <chrono>
#include <cstdlib>
#include <thread>
#include <utility>

#include "session_backend.hpp"

namespace rdp::core {

namespace {

std::uint64_t nowMs() {
  const auto now = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now());
  return static_cast<std::uint64_t>(now.time_since_epoch().count());
}

using BackendFactory = std::unique_ptr<SessionBackend> (*)();

struct BackendCandidate {
  const char* name;
  BackendFactory factory;
};

std::vector<BackendCandidate> backendCandidates() {
  const char* preferred_backend = std::getenv("RDPCC_BACKEND");
  if (preferred_backend != nullptr) {
    const std::string backend_name = preferred_backend;
    if (backend_name == "freerdp") {
      return {{"freerdp", &createFreeRdpSessionBackend}};
    }
    if (backend_name == "xfreerdp") {
      return {{"xfreerdp", &createXFreeRdpProcessSessionBackend}};
    }
    if (backend_name == "fake") {
      return {{"fake", &createFakeSessionBackend}};
    }
  }

#if defined(__linux__)
  return {{"xfreerdp", &createXFreeRdpProcessSessionBackend},
          {"freerdp", &createFreeRdpSessionBackend},
          {"fake", &createFakeSessionBackend}};
#else
  return {{"freerdp", &createFreeRdpSessionBackend}, {"fake", &createFakeSessionBackend}};
#endif
}

}  // namespace

Result<void> SessionConfig::validate() const {
  if (host.empty()) {
    return Result<void>::failure(ErrorCode::kInvalidArgument, "host is required");
  }

  if (username.empty()) {
    return Result<void>::failure(ErrorCode::kInvalidArgument, "username is required");
  }

  if (desktopWidth == 0 || desktopHeight == 0) {
    return Result<void>::failure(
        ErrorCode::kInvalidArgument, "desktop size must be greater than zero");
  }

  return Result<void>::success();
}

Session::Session() = default;

Session::~Session() {
  static_cast<void>(close());
}

Result<void> Session::open(const SessionConfig& config) {
  std::lock_guard<std::mutex> lock(mutex_);

  if (state_ == SessionState::kConnected || state_ == SessionState::kRecording) {
    return Result<void>::failure(ErrorCode::kAlreadyConnected, "session is already open");
  }

  const auto validation = config.validate();
  if (!validation.ok()) {
    return validation;
  }

  std::string last_error = "no session backend is available";
  std::unique_ptr<SessionBackend> connected_backend;
  FrameInfo first_frame;

  for (const auto& candidate : backendCandidates()) {
    auto backend = candidate.factory();
    if (backend == nullptr) {
      continue;
    }

    const auto connect_result = backend->connect(config);
    if (!connect_result.ok()) {
      if (!last_error.empty()) {
        last_error += " | ";
      } else {
        last_error.clear();
      }
      last_error += std::string{candidate.name} + ": " + connect_result.error.message;
      continue;
    }

    const auto frame_result = backend->captureFrame();
    if (!frame_result.ok()) {
      const auto ignored = backend->disconnect();
      static_cast<void>(ignored);
      if (!last_error.empty()) {
        last_error += " | ";
      }
      last_error += std::string{candidate.name} + ": " + frame_result.error.message;
      continue;
    }

    connected_backend = std::move(backend);
    first_frame = frame_result.value;
    break;
  }

  if (connected_backend == nullptr) {
    return Result<void>::failure(ErrorCode::kIoFailure, last_error);
  }

  backend_ = std::move(connected_backend);
  config_ = config;
  capabilities_ = backend_->capabilities();
  lastFrame_ = first_frame;
  state_ = SessionState::kConnected;
  frameUpdateCount_ = 1;
  inputStats_ = {};
  recording_ = false;
  recordingPath_.clear();
  stopRequested_ = false;
  publishEvent(SessionEventType::kStateChanged, "session connected");
  publishEvent(SessionEventType::kFrameUpdated, "initial frame ready");

  if (frameThread_.joinable()) {
    frameThread_.join();
  }
  frameThread_ = std::thread(&Session::runFrameLoop, this);
  return Result<void>::success();
}

Result<void> Session::close() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ == SessionState::kIdle || state_ == SessionState::kClosed) {
      return Result<void>::success();
    }
    stopRequested_ = true;
  }

  if (frameThread_.joinable()) {
    frameThread_.join();
  }

  std::lock_guard<std::mutex> lock(mutex_);
  if (backend_ != nullptr) {
    const auto disconnectResult = backend_->disconnect();
    if (!disconnectResult.ok()) {
      return disconnectResult;
    }
  }

  backend_.reset();
  recording_ = false;
  recordingPath_.clear();
  config_.reset();
  lastFrame_ = {};
  state_ = SessionState::kClosed;
  publishEvent(SessionEventType::kStateChanged, "session closed");
  return Result<void>::success();
}

Result<FrameInfo> Session::captureFrame() const {
  std::lock_guard<std::mutex> lock(mutex_);
  if (state_ != SessionState::kConnected && state_ != SessionState::kRecording) {
    return Result<FrameInfo>::failure(ErrorCode::kNotConnected, "session is not connected");
  }

  return Result<FrameInfo>::success(lastFrame_);
}

Result<void> Session::sendKey(const KeyInput& input) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (backend_ == nullptr) {
    return Result<void>::failure(ErrorCode::kNotConnected, "session is not connected");
  }

  const auto result = backend_->sendKey(input);
  if (!result.ok()) {
    return result;
  }

  ++inputStats_.keyEvents;
  publishEvent(SessionEventType::kInputDispatched, "key input dispatched");
  return Result<void>::success();
}

Result<void> Session::sendText(const std::string& text) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (backend_ == nullptr) {
    return Result<void>::failure(ErrorCode::kNotConnected, "session is not connected");
  }

  const auto result = backend_->sendText(text);
  if (!result.ok()) {
    return result;
  }

  inputStats_.keyEvents += text.size();
  publishEvent(SessionEventType::kInputDispatched, "text input dispatched");
  return Result<void>::success();
}

Result<void> Session::sendPointer(const PointerInput& input) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (backend_ == nullptr) {
    return Result<void>::failure(ErrorCode::kNotConnected, "session is not connected");
  }

  const auto result = backend_->sendPointer(input);
  if (!result.ok()) {
    return result;
  }

  ++inputStats_.pointerEvents;
  publishEvent(SessionEventType::kInputDispatched, "pointer input dispatched");
  return Result<void>::success();
}

Result<void> Session::startRecording(const RecordingOptions& options) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (state_ != SessionState::kConnected) {
    return Result<void>::failure(ErrorCode::kInvalidState, "session must be connected before recording");
  }
  if (backend_ == nullptr) {
    return Result<void>::failure(ErrorCode::kNotConnected, "session backend is unavailable");
  }

  const auto result = backend_->startRecording(options);
  if (!result.ok()) {
    return result;
  }

  recording_ = true;
  recordingPath_ = options.outputPath;
  state_ = SessionState::kRecording;
  publishEvent(SessionEventType::kRecordingChanged, "recording started");
  publishEvent(SessionEventType::kStateChanged, "session entered recording state");
  return Result<void>::success();
}

Result<void> Session::stopRecording() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (backend_ == nullptr) {
    return Result<void>::failure(ErrorCode::kNotConnected, "session backend is unavailable");
  }

  const auto result = backend_->stopRecording();
  if (!result.ok()) {
    return result;
  }

  recording_ = false;
  recordingPath_.clear();
  state_ = SessionState::kConnected;
  publishEvent(SessionEventType::kRecordingChanged, "recording stopped");
  publishEvent(SessionEventType::kStateChanged, "session returned to connected state");
  return Result<void>::success();
}

SessionSnapshot Session::snapshot() const {
  std::lock_guard<std::mutex> lock(mutex_);
  SessionSnapshot snapshot;
  snapshot.state = state_;
  snapshot.usesNativeBackend = capabilities_.usesNativeRdpBackend;
  snapshot.recording = recording_;
  snapshot.frameUpdateCount = frameUpdateCount_;
  snapshot.lastFrameTimestampMs = lastFrame_.timestampMs;
  snapshot.width = lastFrame_.width;
  snapshot.height = lastFrame_.height;
  snapshot.inputStats = inputStats_;
  return snapshot;
}

std::vector<SessionEvent> Session::consumeEvents() {
  std::lock_guard<std::mutex> lock(mutex_);
  std::vector<SessionEvent> events(events_.begin(), events_.end());
  events_.clear();
  return events;
}

SessionState Session::state() const noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  return state_;
}

const SessionCapabilities& Session::capabilities() const noexcept {
  return capabilities_;
}

const std::optional<SessionConfig>& Session::config() const noexcept {
  return config_;
}

void Session::publishEvent(SessionEventType type, std::string message) {
  events_.push_back(SessionEvent{.type = type, .state = state_, .timestampMs = nowMs(), .message = std::move(message)});
  if (events_.size() > 128) {
    events_.pop_front();
  }
}

void Session::runFrameLoop() {
  while (true) {
    SessionBackend* active_backend = nullptr;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (stopRequested_ || backend_ == nullptr) {
        return;
      }
      active_backend = backend_.get();
    }

    std::optional<FrameInfo> next_frame;
    const auto tickResult = active_backend->tick();
    if (tickResult.ok() && tickResult.value) {
      const auto frameResult = active_backend->captureFrame();
      if (frameResult.ok()) {
        next_frame = frameResult.value;
      }
    }

    if (next_frame.has_value()) {
      std::lock_guard<std::mutex> lock(mutex_);
      if (stopRequested_ || backend_.get() != active_backend) {
        return;
      }
      lastFrame_ = *next_frame;
      ++frameUpdateCount_;
      publishEvent(SessionEventType::kFrameUpdated, "frame updated");
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
}

}  // namespace rdp::core
