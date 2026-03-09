#include "session_backend.hpp"

#if defined(RDP_CORE_WITH_FREERDP) && RDP_CORE_WITH_FREERDP && \
    defined(__has_include) && __has_include(<freerdp/freerdp.h>) && \
    __has_include(<freerdp/settings.h>) && __has_include(<freerdp/input.h>) && \
    __has_include(<freerdp/gdi/gdi.h>) && __has_include(<freerdp/codec/color.h>)

#include <chrono>
#include <cstring>

#include <freerdp/codec/color.h>
#include <freerdp/freerdp.h>
#include <freerdp/gdi/gdi.h>
#include <freerdp/input.h>
#include <freerdp/settings.h>

namespace rdp::core {

namespace {

std::uint64_t nowMs() {
  const auto now = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now());
  return static_cast<std::uint64_t>(now.time_since_epoch().count());
}

class FreeRdpSessionBackend final : public SessionBackend {
 public:
  ~FreeRdpSessionBackend() override {
    const auto ignored = disconnect();
    static_cast<void>(ignored);
  }

  Result<void> connect(const SessionConfig& config) override {
    instance_ = freerdp_new();
    if (instance_ == nullptr) {
      return Result<void>::failure(ErrorCode::kIoFailure, "freerdp_new failed");
    }

    instance_->ContextSize = sizeof(rdpContext);
    instance_->PreConnect = &FreeRdpSessionBackend::preConnect;
    instance_->PostConnect = &FreeRdpSessionBackend::postConnect;

    if (!freerdp_context_new(instance_)) {
      freerdp_free(instance_);
      instance_ = nullptr;
      return Result<void>::failure(ErrorCode::kIoFailure, "freerdp_context_new failed");
    }

    rdpSettings* settings = instance_->context->settings;
    if ((settings == nullptr) || !applySettings(settings, config)) {
      freerdp_context_free(instance_);
      freerdp_free(instance_);
      instance_ = nullptr;
      return Result<void>::failure(ErrorCode::kInvalidArgument, "failed to configure FreeRDP settings");
    }

    if (!freerdp_connect(instance_)) {
      const UINT32 lastError = freerdp_get_last_error(instance_->context);
      disconnect();
      return Result<void>::failure(ErrorCode::kIoFailure,
                                   std::string{"freerdp_connect failed, error="} + std::to_string(lastError));
    }

    connected_ = true;
    config_ = config;
    return refreshFrameFromGdi();
  }

  Result<void> disconnect() override {
    if (instance_ != nullptr) {
      if (connected_) {
        freerdp_disconnect(instance_);
      }

      if (instance_->context != nullptr && instance_->context->gdi != nullptr) {
        gdi_free(instance_);
      }

      freerdp_context_free(instance_);
      freerdp_free(instance_);
      instance_ = nullptr;
    }

    connected_ = false;
    recording_ = false;
    frame_ = {};
    return Result<void>::success();
  }

  Result<FrameInfo> captureFrame() override {
    const auto refresh = refreshFrameFromGdi();
    if (!refresh.ok()) {
      return Result<FrameInfo>::failure(refresh.error.code, refresh.error.message);
    }
    return Result<FrameInfo>::success(frame_);
  }

  Result<void> sendKey(const KeyInput& input) override {
    if (!connected_ || instance_ == nullptr || instance_->context == nullptr || instance_->context->input == nullptr) {
      return Result<void>::failure(ErrorCode::kNotConnected, "FreeRDP input is unavailable");
    }
    if (!freerdp_input_send_keyboard_event_ex(instance_->context->input, input.pressed ? TRUE : FALSE,
                                              input.scanCode)) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to send keyboard event");
    }
    return Result<void>::success();
  }

  Result<void> sendPointer(const PointerInput& input) override {
    if (!connected_ || instance_ == nullptr || instance_->context == nullptr || instance_->context->input == nullptr) {
      return Result<void>::failure(ErrorCode::kNotConnected, "FreeRDP input is unavailable");
    }
    if (!freerdp_input_send_mouse_event(instance_->context->input, input.buttonMask,
                                        static_cast<UINT16>(input.x), static_cast<UINT16>(input.y))) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to send mouse event");
    }
    return Result<void>::success();
  }

  Result<void> sendText(const std::string& text) override {
    if (!connected_ || instance_ == nullptr || instance_->context == nullptr || instance_->context->input == nullptr) {
      return Result<void>::failure(ErrorCode::kNotConnected, "FreeRDP input is unavailable");
    }
    if (text.empty()) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "text is required");
    }
    for (const unsigned char ch : text) {
      if (!freerdp_input_send_unicode_keyboard_event(instance_->context->input, 0, ch) ||
          !freerdp_input_send_unicode_keyboard_event(instance_->context->input, KBD_FLAGS_RELEASE, ch)) {
        return Result<void>::failure(ErrorCode::kIoFailure, "failed to send unicode keyboard event");
      }
    }
    return Result<void>::success();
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
    if (!connected_ || instance_ == nullptr) {
      return Result<bool>::failure(ErrorCode::kNotConnected, "FreeRDP session is not connected");
    }
    if (!freerdp_check_fds(instance_)) {
      return Result<bool>::failure(ErrorCode::kIoFailure, "freerdp_check_fds failed");
    }
    const auto refresh = refreshFrameFromGdi();
    if (!refresh.ok()) {
      return Result<bool>::failure(refresh.error.code, refresh.error.message);
    }
    return Result<bool>::success(true);
  }

  [[nodiscard]] SessionCapabilities capabilities() const override {
    SessionCapabilities caps;
    caps.supportsScreenCapture = true;
    caps.supportsKeyInput = true;
    caps.supportsPointerInput = true;
    caps.supportsRecording = true;
    caps.usesNativeRdpBackend = true;
    return caps;
  }

 private:
  static BOOL preConnect(freerdp* instance) {
    return instance != nullptr ? TRUE : FALSE;
  }

  static BOOL postConnect(freerdp* instance) {
    if (instance == nullptr) {
      return FALSE;
    }
    return gdi_init(instance, PIXEL_FORMAT_BGRA32);
  }

  static bool applySettings(rdpSettings* settings, const SessionConfig& config) {
    return freerdp_settings_set_string(settings, FreeRDP_ServerHostname, config.host.c_str()) &&
           freerdp_settings_set_uint32(settings, FreeRDP_ServerPort, config.port) &&
           freerdp_settings_set_string(settings, FreeRDP_Username, config.username.c_str()) &&
           (config.password.empty() || freerdp_settings_set_string(settings, FreeRDP_Password, config.password.c_str())) &&
           freerdp_settings_set_uint32(settings, FreeRDP_DesktopWidth, config.desktopWidth) &&
           freerdp_settings_set_uint32(settings, FreeRDP_DesktopHeight, config.desktopHeight) &&
           freerdp_settings_set_bool(settings, FreeRDP_RedirectClipboard, config.enableClipboard ? TRUE : FALSE) &&
           freerdp_settings_set_bool(settings, FreeRDP_IgnoreCertificate, TRUE);
  }

  Result<void> refreshFrameFromGdi() {
    if (!connected_ || instance_ == nullptr || instance_->context == nullptr || instance_->context->gdi == nullptr) {
      return Result<void>::failure(ErrorCode::kNotConnected, "FreeRDP GDI surface is unavailable");
    }

    const rdpGdi* gdi = instance_->context->gdi;
    if (gdi->primary_buffer == nullptr || gdi->width <= 0 || gdi->height <= 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "FreeRDP primary buffer is unavailable");
    }

    FrameInfo nextFrame;
    nextFrame.width = static_cast<std::uint32_t>(gdi->width);
    nextFrame.height = static_cast<std::uint32_t>(gdi->height);
    nextFrame.stride = gdi->stride;
    nextFrame.timestampMs = nowMs();
    nextFrame.pixels.resize(static_cast<std::size_t>(gdi->stride) * nextFrame.height);
    std::memcpy(nextFrame.pixels.data(), gdi->primary_buffer, nextFrame.pixels.size());
    frame_ = std::move(nextFrame);
    return Result<void>::success();
  }

  freerdp* instance_{nullptr};
  std::optional<SessionConfig> config_;
  FrameInfo frame_{};
  bool connected_{false};
  bool recording_{false};
};

}  // namespace

std::unique_ptr<SessionBackend> createFreeRdpSessionBackend() {
  return std::make_unique<FreeRdpSessionBackend>();
}

bool isFreeRdpBackendCompiled() {
  return true;
}

std::unique_ptr<SessionBackend> createSessionBackend() {
  return createFreeRdpSessionBackend();
}

}  // namespace rdp::core

#else

namespace rdp::core {

std::unique_ptr<SessionBackend> createFreeRdpSessionBackend() {
  return nullptr;
}

bool isFreeRdpBackendCompiled() {
  return false;
}

std::unique_ptr<SessionBackend> createSessionBackend() {
  return createFakeSessionBackend();
}

}  // namespace rdp::core

#endif
