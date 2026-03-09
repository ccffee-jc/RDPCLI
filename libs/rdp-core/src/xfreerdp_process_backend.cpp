#include "session_backend.hpp"

#if defined(__linux__) && defined(__has_include) && __has_include(<X11/Xlib.h>) && \
    __has_include(<X11/extensions/XTest.h>)

#include <X11/keysym.h>
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>

#include <chrono>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace rdp::core {

namespace {

using namespace std::chrono_literals;

std::uint64_t nowMs() {
  const auto now = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now());
  return static_cast<std::uint64_t>(now.time_since_epoch().count());
}

bool fileExists(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::exists(path, error);
}

std::optional<std::string> findExecutable(std::string_view name) {
  const char* path_value = std::getenv("PATH");
  if (path_value == nullptr) {
    return std::nullopt;
  }

  std::stringstream stream(path_value);
  std::string segment;
  while (std::getline(stream, segment, ':')) {
    if (segment.empty()) {
      continue;
    }
    std::filesystem::path candidate = std::filesystem::path(segment) / std::string{name};
    if (::access(candidate.c_str(), X_OK) == 0) {
      return candidate.string();
    }
  }
  return std::nullopt;
}

std::string readSmallFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input.is_open()) {
    return {};
  }
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

std::string trimLog(std::string text) {
  constexpr std::size_t kMaxBytes = 1200;
  if (text.size() > kMaxBytes) {
    text = text.substr(text.size() - kMaxBytes);
  }
  while (!text.empty() && (text.front() == '\n' || text.front() == '\r')) {
    text.erase(text.begin());
  }
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
    text.pop_back();
  }
  return text;
}

bool waitForPath(const std::filesystem::path& path, std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    if (fileExists(path)) {
      return true;
    }
    std::this_thread::sleep_for(100ms);
  }
  return false;
}

bool isProcessAlive(pid_t pid) {
  if (pid <= 0) {
    return false;
  }
  return (::kill(pid, 0) == 0) || (errno == EPERM);
}

void terminateProcess(pid_t* pid, int signal_value, std::chrono::milliseconds grace_period) {
  if (pid == nullptr || *pid <= 0) {
    return;
  }

  ::kill(*pid, signal_value);
  const auto deadline = std::chrono::steady_clock::now() + grace_period;
  int status = 0;
  while (std::chrono::steady_clock::now() < deadline) {
    const pid_t result = ::waitpid(*pid, &status, WNOHANG);
    if (result == *pid) {
      *pid = -1;
      return;
    }
    std::this_thread::sleep_for(100ms);
  }
}

void reapProcess(pid_t* pid) {
  if (pid == nullptr || *pid <= 0) {
    return;
  }
  int status = 0;
  if (::waitpid(*pid, &status, WNOHANG) == *pid) {
    *pid = -1;
  }
}

std::optional<int> allocateDisplayNumber() {
  for (int display = 90; display < 140; ++display) {
    const auto socket_path = std::filesystem::path{"/tmp/.X11-unix"} / ("X" + std::to_string(display));
    const auto lock_path = std::filesystem::path{"/tmp"} / (".X" + std::to_string(display) + "-lock");
    if (!fileExists(socket_path) && !fileExists(lock_path)) {
      return display;
    }
  }
  return std::nullopt;
}

std::vector<char*> buildArgv(const std::vector<std::string>& args) {
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (const auto& arg : args) {
    argv.push_back(const_cast<char*>(arg.c_str()));
  }
  argv.push_back(nullptr);
  return argv;
}

pid_t spawnProcess(const std::vector<std::string>& args, const std::filesystem::path& log_path,
                   const std::optional<std::string>& display_name = std::nullopt) {
  if (args.empty()) {
    return -1;
  }

  const pid_t pid = ::fork();
  if (pid != 0) {
    return pid;
  }

  if (display_name.has_value()) {
    ::setenv("DISPLAY", display_name->c_str(), 1);
  }

  const int log_fd = ::open(log_path.c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
  if (log_fd >= 0) {
    ::dup2(log_fd, STDOUT_FILENO);
    ::dup2(log_fd, STDERR_FILENO);
    ::close(log_fd);
  }

  const long max_fd = ::sysconf(_SC_OPEN_MAX);
  for (int fd = 3; fd < (max_fd > 0 ? max_fd : 256); ++fd) {
    ::close(fd);
  }

  const auto argv = buildArgv(args);
  ::execvp(argv[0], argv.data());
  _exit(127);
}

int runProcess(const std::vector<std::string>& args, const std::filesystem::path& log_path,
               const std::optional<std::string>& display_name = std::nullopt) {
  const pid_t pid = spawnProcess(args, log_path, display_name);
  if (pid <= 0) {
    return -1;
  }

  int status = 0;
  if (::waitpid(pid, &status, 0) != pid) {
    return -1;
  }

  if (!WIFEXITED(status)) {
    return -1;
  }
  return WEXITSTATUS(status);
}

bool readNextToken(std::istream& input, std::string* token) {
  if (token == nullptr) {
    return false;
  }

  token->clear();
  char ch = '\0';
  while (input.get(ch)) {
    if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
      continue;
    }
    if (ch == '#') {
      std::string ignored;
      std::getline(input, ignored);
      continue;
    }
    token->push_back(ch);
    break;
  }

  if (token->empty()) {
    return false;
  }

  while (input.get(ch)) {
    if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
      break;
    }
    token->push_back(ch);
  }
  return true;
}

Result<FrameInfo> loadPpmFrame(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input.is_open()) {
    return Result<FrameInfo>::failure(ErrorCode::kIoFailure, "failed to open captured frame");
  }

  std::string magic;
  std::string width_token;
  std::string height_token;
  std::string max_value_token;
  if (!readNextToken(input, &magic) || !readNextToken(input, &width_token) ||
      !readNextToken(input, &height_token) || !readNextToken(input, &max_value_token)) {
    return Result<FrameInfo>::failure(ErrorCode::kIoFailure, "invalid ppm header");
  }
  if (magic != "P6") {
    return Result<FrameInfo>::failure(ErrorCode::kIoFailure, "unsupported ppm format");
  }

  const auto width = std::stoul(width_token);
  const auto height = std::stoul(height_token);
  const auto max_value = std::stoul(max_value_token);
  if (max_value != 255 || width == 0 || height == 0) {
    return Result<FrameInfo>::failure(ErrorCode::kIoFailure, "unsupported ppm dimensions");
  }

  FrameInfo frame;
  frame.width = static_cast<std::uint32_t>(width);
  frame.height = static_cast<std::uint32_t>(height);
  frame.stride = frame.width * 4U;
  frame.timestampMs = nowMs();
  frame.pixels.resize(static_cast<std::size_t>(frame.stride) * frame.height, 0xff);

  std::vector<std::uint8_t> rgb(frame.width * frame.height * 3U, 0);
  input.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
  if (input.gcount() != static_cast<std::streamsize>(rgb.size())) {
    return Result<FrameInfo>::failure(ErrorCode::kIoFailure, "ppm pixel payload is incomplete");
  }

  for (std::size_t index = 0, pixel_index = 0; index < rgb.size(); index += 3, pixel_index += 4) {
    frame.pixels[pixel_index + 0] = rgb[index + 2];
    frame.pixels[pixel_index + 1] = rgb[index + 1];
    frame.pixels[pixel_index + 2] = rgb[index + 0];
  }

  return Result<FrameInfo>::success(std::move(frame));
}

unsigned int mapButtonMask(std::uint32_t button_mask) {
  if ((button_mask & 0x1000U) != 0U) {
    return 1U;
  }
  if ((button_mask & 0x4000U) != 0U) {
    return 2U;
  }
  if ((button_mask & 0x2000U) != 0U) {
    return 3U;
  }
  return 0U;
}

class XFreeRdpProcessSessionBackend final : public SessionBackend {
 public:
  ~XFreeRdpProcessSessionBackend() override {
    const auto ignored = disconnect();
    static_cast<void>(ignored);
  }

  Result<void> connect(const SessionConfig& config) override {
    if (!ensureDependencies()) {
      return Result<void>::failure(ErrorCode::kUnsupported, dependency_error_);
    }

    const auto display_number = allocateDisplayNumber();
    if (!display_number.has_value()) {
      return Result<void>::failure(ErrorCode::kIoFailure, "no free X display is available");
    }

    config_ = config;
    display_number_ = *display_number;
    display_name_ = ":" + std::to_string(display_number_);
    work_dir_ = std::filesystem::temp_directory_path() /
                ("rdpcc-xfreerdp-" + std::to_string(::getpid()) + "-" + std::to_string(nowMs()));
    std::filesystem::create_directories(work_dir_);

    xvfb_log_path_ = work_dir_ / "xvfb.log";
    xfreerdp_log_path_ = work_dir_ / "xfreerdp.log";
    ffmpeg_log_path_ = work_dir_ / "ffmpeg.log";
    capture_path_ = work_dir_ / "capture.ppm";

    xvfb_pid_ = spawnProcess({"Xvfb", display_name_, "-screen", "0",
                              std::to_string(config.desktopWidth) + "x" +
                                  std::to_string(config.desktopHeight) + "x24",
                              "-nolisten", "tcp"},
                             xvfb_log_path_);
    if (xvfb_pid_ <= 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to start Xvfb");
    }

    const auto socket_path = std::filesystem::path{"/tmp/.X11-unix"} / ("X" + std::to_string(display_number_));
    if (!waitForPath(socket_path, 8s)) {
      return Result<void>::failure(ErrorCode::kIoFailure, "Xvfb did not become ready");
    }

    x_display_ = ::XOpenDisplay(display_name_.c_str());
    if (x_display_ == nullptr) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to open X display");
    }

    std::vector<std::string> args = {
        "xfreerdp",
        "/v:" + config.host + ":" + std::to_string(config.port),
        "/u:" + config.username,
        "/p:" + config.password,
        "/cert:ignore",
        "/size:" + std::to_string(config.desktopWidth) + "x" + std::to_string(config.desktopHeight),
        "/log-level:WARN",
    };
    if (!config.enableClipboard) {
      args.push_back("-clipboard");
    }

    xfreerdp_pid_ = spawnProcess(args, xfreerdp_log_path_, display_name_);
    if (xfreerdp_pid_ <= 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to start xfreerdp");
    }

    const auto deadline = std::chrono::steady_clock::now() + 20s;
    while (std::chrono::steady_clock::now() < deadline) {
      if (!isProcessAlive(xfreerdp_pid_)) {
        return Result<void>::failure(ErrorCode::kIoFailure, composeConnectFailure("xfreerdp exited early"));
      }
      focusPrimaryWindow();
      const auto frame_result = captureFrame();
      if (frame_result.ok() && frame_result.value.width > 0 && frame_result.value.height > 0 &&
          hasTopLevelWindow()) {
        frame_ = frame_result.value;
        connected_ = true;
        return Result<void>::success();
      }
      std::this_thread::sleep_for(500ms);
    }

    return Result<void>::failure(ErrorCode::kIoFailure, composeConnectFailure("timed out waiting for desktop"));
  }

  Result<void> disconnect() override {
    stopRecordingProcess();

    terminateProcess(&xfreerdp_pid_, SIGTERM, 2s);
    terminateProcess(&xfreerdp_pid_, SIGKILL, 500ms);
    reapProcess(&xfreerdp_pid_);

    if (x_display_ != nullptr) {
      ::XCloseDisplay(x_display_);
      x_display_ = nullptr;
    }

    terminateProcess(&xvfb_pid_, SIGTERM, 2s);
    terminateProcess(&xvfb_pid_, SIGKILL, 500ms);
    reapProcess(&xvfb_pid_);

    connected_ = false;
    recording_ = false;
    frame_ = {};
    config_.reset();

    if (!work_dir_.empty()) {
      std::error_code error;
      std::filesystem::remove_all(work_dir_, error);
    }

    work_dir_.clear();
    capture_path_.clear();
    xfreerdp_log_path_.clear();
    xvfb_log_path_.clear();
    ffmpeg_log_path_.clear();
    display_name_.clear();
    display_number_ = -1;
    return Result<void>::success();
  }

  Result<FrameInfo> captureFrame() override {
    if (!connectedCandidate()) {
      return Result<FrameInfo>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
    }

    const int rc = runProcess({"ffmpeg", "-y", "-v", "error", "-video_size",
                               std::to_string(config_->desktopWidth) + "x" + std::to_string(config_->desktopHeight),
                               "-f", "x11grab", "-i", display_name_, "-frames:v", "1",
                               capture_path_.string()},
                              ffmpeg_log_path_, display_name_);
    if (rc != 0) {
      return Result<FrameInfo>::failure(ErrorCode::kIoFailure, composeCaptureFailure());
    }

    const auto frame_result = loadPpmFrame(capture_path_);
    if (!frame_result.ok()) {
      return frame_result;
    }

    frame_ = frame_result.value;
    return frame_result;
  }

  Result<void> sendKey(const KeyInput& input) override {
    if (!connectedCandidate()) {
      return Result<void>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
    }
    if (input.scanCode == 0 || input.scanCode > 247U) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "unsupported scanCode for X11 backend");
    }

    focusPrimaryWindow();
    const KeyCode keycode = static_cast<KeyCode>(input.scanCode + 8U);
    if (::XTestFakeKeyEvent(x_display_, keycode, input.pressed ? True : False, CurrentTime) == 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to inject key event through XTest");
    }
    ::XFlush(x_display_);
    return Result<void>::success();
  }

  Result<void> sendPointer(const PointerInput& input) override {
    if (!connectedCandidate()) {
      return Result<void>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
    }
    if (input.x < 0 || input.y < 0) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "pointer coordinates must be non-negative");
    }

    focusPrimaryWindow();
    if (::XTestFakeMotionEvent(x_display_, DefaultScreen(x_display_), input.x, input.y, CurrentTime) == 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to move pointer through XTest");
    }

    const unsigned int button = mapButtonMask(input.buttonMask);
    if (button != 0U) {
      const Bool pressed = input.pressed ? True : False;
      if (::XTestFakeButtonEvent(x_display_, button, pressed, CurrentTime) == 0) {
        return Result<void>::failure(ErrorCode::kIoFailure, "failed to send pointer button through XTest");
      }
    }

    ::XFlush(x_display_);
    return Result<void>::success();
  }

  Result<void> sendText(const std::string& text) override {
    if (!connectedCandidate()) {
      return Result<void>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
    }
    if (text.empty()) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "text is required");
    }

    focusPrimaryWindow();
    for (const unsigned char ch : text) {
      if (ch == '\n') {
        if (::XTestFakeKeyEvent(x_display_, XKeysymToKeycode(x_display_, XK_Return), True, CurrentTime) == 0 ||
            ::XTestFakeKeyEvent(x_display_, XKeysymToKeycode(x_display_, XK_Return), False, CurrentTime) == 0) {
          return Result<void>::failure(ErrorCode::kIoFailure, "failed to inject newline through XTest");
        }
        continue;
      }

      KeySym keysym = NoSymbol;
      bool needs_shift = false;
      if (ch >= 'A' && ch <= 'Z') {
        keysym = XStringToKeysym(std::string(1, static_cast<char>(ch + ('a' - 'A'))).c_str());
        needs_shift = true;
      } else {
        keysym = XStringToKeysym(std::string(1, static_cast<char>(ch)).c_str());
      }
      if (keysym == NoSymbol) {
        return Result<void>::failure(ErrorCode::kUnsupported, "unsupported text character");
      }

      const KeyCode keycode = XKeysymToKeycode(x_display_, keysym);
      if (keycode == 0) {
        return Result<void>::failure(ErrorCode::kUnsupported, "failed to map text character to keycode");
      }

      if (needs_shift && ::XTestFakeKeyEvent(x_display_, XKeysymToKeycode(x_display_, XK_Shift_L), True, CurrentTime) == 0) {
        return Result<void>::failure(ErrorCode::kIoFailure, "failed to press shift through XTest");
      }
      if (::XTestFakeKeyEvent(x_display_, keycode, True, CurrentTime) == 0 ||
          ::XTestFakeKeyEvent(x_display_, keycode, False, CurrentTime) == 0) {
        return Result<void>::failure(ErrorCode::kIoFailure, "failed to inject text key through XTest");
      }
      if (needs_shift && ::XTestFakeKeyEvent(x_display_, XKeysymToKeycode(x_display_, XK_Shift_L), False, CurrentTime) == 0) {
        return Result<void>::failure(ErrorCode::kIoFailure, "failed to release shift through XTest");
      }
    }

    ::XFlush(x_display_);
    return Result<void>::success();
  }

  Result<void> startRecording(const RecordingOptions& options) override {
    if (!connectedCandidate()) {
      return Result<void>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
    }
    if (options.outputPath.empty()) {
      return Result<void>::failure(ErrorCode::kInvalidArgument, "recording outputPath is required");
    }
    if (recording_) {
      return Result<void>::failure(ErrorCode::kInvalidState, "recording is already active");
    }

    recording_pid_ = spawnProcess({"ffmpeg", "-y", "-v", "error", "-video_size",
                                   std::to_string(config_->desktopWidth) + "x" + std::to_string(config_->desktopHeight),
                                   "-framerate", "15", "-f", "x11grab", "-i", display_name_,
                                   "-pix_fmt", "yuv420p", options.outputPath},
                                  ffmpeg_log_path_, display_name_);
    if (recording_pid_ <= 0) {
      return Result<void>::failure(ErrorCode::kIoFailure, "failed to start ffmpeg recording");
    }

    recording_ = true;
    return Result<void>::success();
  }

  Result<void> stopRecording() override {
    if (!recording_) {
      return Result<void>::failure(ErrorCode::kInvalidState, "recording is not active");
    }

    stopRecordingProcess();
    recording_ = false;
    return Result<void>::success();
  }

  Result<bool> tick() override {
    if (!connectedCandidate()) {
      return Result<bool>::failure(ErrorCode::kNotConnected, "xfreerdp session is not connected");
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
  bool ensureDependencies() {
    if (auto executable = findExecutable("xfreerdp"); executable.has_value()) {
      xfreerdp_path_ = *executable;
    } else {
      dependency_error_ = "xfreerdp is unavailable";
      return false;
    }

    if (auto executable = findExecutable("Xvfb"); executable.has_value()) {
      xvfb_path_ = *executable;
    } else {
      dependency_error_ = "Xvfb is unavailable";
      return false;
    }

    if (auto executable = findExecutable("ffmpeg"); executable.has_value()) {
      ffmpeg_path_ = *executable;
    } else {
      dependency_error_ = "ffmpeg is unavailable";
      return false;
    }

    dependency_error_.clear();
    return true;
  }

  bool connectedCandidate() const {
    return config_.has_value() && x_display_ != nullptr && isProcessAlive(xfreerdp_pid_);
  }

  bool hasTopLevelWindow() const {
    if (x_display_ == nullptr) {
      return false;
    }

    Window root = DefaultRootWindow(x_display_);
    Window parent = 0;
    Window* children = nullptr;
    unsigned int child_count = 0;
    const Status status = ::XQueryTree(x_display_, root, &root, &parent, &children, &child_count);
    if (children != nullptr) {
      ::XFree(children);
    }
    return status != 0 && child_count > 0;
  }

  void focusPrimaryWindow() {
    if (x_display_ == nullptr) {
      return;
    }

    Window root = DefaultRootWindow(x_display_);
    Window root_return = 0;
    Window parent_return = 0;
    Window* children = nullptr;
    unsigned int child_count = 0;
    if (::XQueryTree(x_display_, root, &root_return, &parent_return, &children, &child_count) == 0 ||
        child_count == 0 || children == nullptr) {
      if (children != nullptr) {
        ::XFree(children);
      }
      return;
    }

    const Window target = children[child_count - 1];
    ::XRaiseWindow(x_display_, target);
    ::XSetInputFocus(x_display_, target, RevertToParent, CurrentTime);
    ::XFlush(x_display_);
    ::XFree(children);
  }

  std::string composeConnectFailure(const std::string& prefix) const {
    const std::string log = trimLog(readSmallFile(xfreerdp_log_path_));
    if (log.empty()) {
      return prefix;
    }
    return prefix + ": " + log;
  }

  std::string composeCaptureFailure() const {
    const std::string log = trimLog(readSmallFile(ffmpeg_log_path_));
    if (log.empty()) {
      return "ffmpeg capture failed";
    }
    return "ffmpeg capture failed: " + log;
  }

  void stopRecordingProcess() {
    terminateProcess(&recording_pid_, SIGINT, 3s);
    terminateProcess(&recording_pid_, SIGTERM, 1s);
    terminateProcess(&recording_pid_, SIGKILL, 500ms);
    reapProcess(&recording_pid_);
  }

  std::optional<SessionConfig> config_;
  Display* x_display_{nullptr};
  FrameInfo frame_{};
  std::filesystem::path work_dir_;
  std::filesystem::path capture_path_;
  std::filesystem::path xvfb_log_path_;
  std::filesystem::path xfreerdp_log_path_;
  std::filesystem::path ffmpeg_log_path_;
  std::string display_name_;
  std::string dependency_error_;
  std::string xfreerdp_path_;
  std::string xvfb_path_;
  std::string ffmpeg_path_;
  int display_number_{-1};
  pid_t xvfb_pid_{-1};
  pid_t xfreerdp_pid_{-1};
  pid_t recording_pid_{-1};
  bool connected_{false};
  bool recording_{false};
};

}  // namespace

std::unique_ptr<SessionBackend> createXFreeRdpProcessSessionBackend() {
  return std::make_unique<XFreeRdpProcessSessionBackend>();
}

bool isXFreeRdpProcessBackendCompiled() {
  return true;
}

}  // namespace rdp::core

#else

namespace rdp::core {

std::unique_ptr<SessionBackend> createXFreeRdpProcessSessionBackend() {
  return nullptr;
}

bool isXFreeRdpProcessBackendCompiled() {
  return false;
}

}  // namespace rdp::core

#endif
