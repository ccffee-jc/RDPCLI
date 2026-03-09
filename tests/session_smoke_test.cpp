#include <iostream>
#include <thread>

#include "rdp/core/frame_io.hpp"
#include "rdp/core/session.hpp"

namespace {

int Fail(const std::string& message) {
  std::cerr << message << std::endl;
  return 1;
}

}  // namespace

int main() {
  rdp::core::Session session;
  rdp::core::SessionConfig config;
  config.host = "127.0.0.1";
  config.username = "demo";

  const auto open_result = session.open(config);
  if (!open_result.ok()) {
    return Fail("session.open should succeed for a valid placeholder config");
  }

  const auto frame_result = session.captureFrame();
  if (!frame_result.ok() || frame_result.value.empty()) {
    return Fail("captureFrame should return a placeholder frame after open");
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(150));
  const auto snapshot = session.snapshot();
  if (snapshot.frameUpdateCount < 2 || snapshot.width == 0 || snapshot.height == 0) {
    return Fail("snapshot should report active frame updates after open");
  }

  const auto export_result = rdp::core::saveFrameAsPpm(frame_result.value, "session_smoke.ppm");
  if (!export_result.ok()) {
    return Fail("saveFrameAsPpm should export the placeholder frame");
  }

  rdp::core::RecordingOptions options;
  options.outputPath = "demo.mp4";
  const auto record_result = session.startRecording(options);
  if (!record_result.ok()) {
    return Fail("startRecording should succeed after open");
  }

  rdp::core::KeyInput key_input;
  key_input.scanCode = 30;
  if (!session.sendKey(key_input).ok()) {
    return Fail("sendKey should succeed for a connected session");
  }

  rdp::core::PointerInput pointer_input;
  pointer_input.x = 16;
  pointer_input.y = 24;
  if (!session.sendPointer(pointer_input).ok()) {
    return Fail("sendPointer should succeed for a connected session");
  }

  if (!session.sendText("hello").ok()) {
    return Fail("sendText should succeed for a connected session");
  }

  const auto events = session.consumeEvents();
  if (events.empty()) {
    return Fail("consumeEvents should expose state and frame activity");
  }

  const auto stop_result = session.stopRecording();
  if (!stop_result.ok()) {
    return Fail("stopRecording should succeed after startRecording");
  }

  const auto close_result = session.close();
  if (!close_result.ok()) {
    return Fail("session.close should succeed");
  }

  return 0;
}
