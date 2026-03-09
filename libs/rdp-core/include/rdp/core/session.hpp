#pragma once

#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "rdp/core/session_config.hpp"

namespace rdp::core {

class SessionBackend;

class Session {
 public:
  Session();
  ~Session();

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;
  Session(Session&&) = delete;
  Session& operator=(Session&&) = delete;

  [[nodiscard]] Result<void> open(const SessionConfig& config);
  [[nodiscard]] Result<void> close();
  [[nodiscard]] Result<FrameInfo> captureFrame() const;
  [[nodiscard]] Result<void> sendKey(const KeyInput& input);
  [[nodiscard]] Result<void> sendText(const std::string& text);
  [[nodiscard]] Result<void> sendPointer(const PointerInput& input);
  [[nodiscard]] Result<void> startRecording(const RecordingOptions& options);
  [[nodiscard]] Result<void> stopRecording();
  [[nodiscard]] SessionSnapshot snapshot() const;
  [[nodiscard]] std::vector<SessionEvent> consumeEvents();

  [[nodiscard]] SessionState state() const noexcept;
  [[nodiscard]] const SessionCapabilities& capabilities() const noexcept;
  [[nodiscard]] const std::optional<SessionConfig>& config() const noexcept;

 private:
  void publishEvent(SessionEventType type, std::string message = {});
  void runFrameLoop();

  std::optional<SessionConfig> config_;
  SessionCapabilities capabilities_{};
  std::string recordingPath_;
  mutable std::mutex mutex_;
  std::unique_ptr<SessionBackend> backend_;
  std::thread frameThread_;
  std::deque<SessionEvent> events_;
  FrameInfo lastFrame_{};
  SessionState state_{SessionState::kIdle};
  InputStats inputStats_{};
  std::uint64_t frameUpdateCount_{0};
  bool recording_{false};
  bool stopRequested_{false};
};

}  // namespace rdp::core
