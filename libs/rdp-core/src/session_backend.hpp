#pragma once

#include <memory>

#include "rdp/core/session.hpp"

namespace rdp::core {

class SessionBackend {
 public:
  virtual ~SessionBackend() = default;

  virtual Result<void> connect(const SessionConfig& config) = 0;
  virtual Result<void> disconnect() = 0;
  virtual Result<FrameInfo> captureFrame() = 0;
  virtual Result<void> sendKey(const KeyInput& input) = 0;
  virtual Result<void> sendText(const std::string& text) = 0;
  virtual Result<void> sendPointer(const PointerInput& input) = 0;
  virtual Result<void> startRecording(const RecordingOptions& options) = 0;
  virtual Result<void> stopRecording() = 0;
  virtual Result<bool> tick() = 0;
  [[nodiscard]] virtual SessionCapabilities capabilities() const = 0;
};

std::unique_ptr<SessionBackend> createFakeSessionBackend();
std::unique_ptr<SessionBackend> createFreeRdpSessionBackend();
std::unique_ptr<SessionBackend> createXFreeRdpProcessSessionBackend();
std::unique_ptr<SessionBackend> createSessionBackend();
bool isFreeRdpBackendCompiled();
bool isXFreeRdpProcessBackendCompiled();

}  // namespace rdp::core
