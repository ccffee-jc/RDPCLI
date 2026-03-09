#include "session_service.hpp"

#include <cstdlib>
#include <sstream>

#include "rdp/core/frame_io.hpp"

namespace rdpcd {

ServiceResult SessionService::handleTokens(const std::vector<std::string>& tokens) {
    if (tokens.empty()) {
        return makeError("empty request");
    }

    const std::string& command = tokens[0];
    if (command == "daemon") {
        return handleDaemon(tokens);
    }
    if (command == "session") {
        return handleSession(tokens);
    }
    if (command == "capture") {
        return handleCapture(tokens);
    }
    if (command == "input") {
        return handleInput(tokens);
    }
    if (command == "record") {
        return handleRecord(tokens);
    }

    return makeError("unknown command");
}

ServiceResult SessionService::handleDaemon(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        return makeError("missing daemon subcommand");
    }

    if (tokens[1] == "ping" || tokens[1] == "status") {
        return makeOk("daemon.ping", "ready");
    }

    if (tokens[1] == "stop") {
        auto result = makeOk("daemon.stop", "stopping");
        result.stop_server = true;
        return result;
    }

    return makeError("unknown daemon subcommand");
}

ServiceResult SessionService::handleSession(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        return makeError("missing session subcommand");
    }

    if (tokens[1] == "open") {
        rdp::core::SessionConfig config;
        config.host = findOption(tokens, "--host");
        config.username = findOption(tokens, "--user");
        config.password = findOption(tokens, "--password");
        config.port = parsePort(findOption(tokens, "--port"), 3389);

        auto session = std::make_unique<rdp::core::Session>();
        const auto open_result = session->open(config);
        if (!open_result.ok()) {
            return makeError(open_result.error.message);
        }

        const std::string session_id = allocateSessionId();
        sessions_[session_id] = std::move(session);
        return makeSessionOpenResult(session_id);
    }

    if (tokens[1] == "close") {
        const std::string session_id = findOption(tokens, "--session");
        std::string error_message;
        if (!requireSession(session_id, sessions_, &error_message)) {
            return makeError(error_message);
        }

        const auto close_result = sessions_[session_id]->close();
        if (!close_result.ok()) {
            return makeError(close_result.error.message);
        }

        sessions_.erase(session_id);
        return makeOk("session.close", session_id);
    }

    if (tokens[1] == "info") {
        const std::string session_id = findOption(tokens, "--session");
        std::string error_message;
        if (!requireSession(session_id, sessions_, &error_message)) {
            return makeError(error_message);
        }

        return makeSessionInfoResult(session_id, sessions_[session_id]->snapshot());
    }

    return makeError("unknown session subcommand");
}

ServiceResult SessionService::handleCapture(const std::vector<std::string>& tokens) {
    const std::string session_id = findOption(tokens, "--session");
    std::string error_message;
    if (!requireSession(session_id, sessions_, &error_message)) {
        return makeError(error_message);
    }

    std::string output = findOption(tokens, "--output");
    if (output.empty()) {
        output = session_id + ".ppm";
    }

    const auto frame_result = sessions_[session_id]->captureFrame();
    if (!frame_result.ok()) {
        return makeError(frame_result.error.message);
    }

    const auto save_result = rdp::core::saveFrameAsPpm(frame_result.value, output);
    if (!save_result.ok()) {
        return makeError(save_result.error.message);
    }

    return makeCaptureResult(session_id, output, frame_result.value.width, frame_result.value.height);
}

ServiceResult SessionService::handleInput(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        return makeError("missing input subcommand");
    }

    const std::string session_id = findOption(tokens, "--session");
    std::string error_message;
    if (!requireSession(session_id, sessions_, &error_message)) {
        return makeError(error_message);
    }

    if (tokens[1] == "key") {
        int code = 0;
        if (!parseInteger(findOption(tokens, "--code"), &code) || code <= 0) {
            return makeError("input key requires a positive --code");
        }
        rdp::core::KeyInput input;
        input.scanCode = static_cast<std::uint32_t>(code);
        input.pressed = findOption(tokens, "--action") != "up";
        const auto result = sessions_[session_id]->sendKey(input);
        return result.ok() ? makeOk("input.key", session_id) : makeError(result.error.message);
    }

    if (tokens[1] == "mouse") {
        int x = 0;
        int y = 0;
        int button_mask = 0;
        if (!parseInteger(findOption(tokens, "--x"), &x) || !parseInteger(findOption(tokens, "--y"), &y)) {
            return makeError("input mouse requires --x and --y");
        }
        static_cast<void>(parseInteger(findOption(tokens, "--button-mask"), &button_mask));
        rdp::core::PointerInput input;
        input.x = x;
        input.y = y;
        input.buttonMask = static_cast<std::uint32_t>(button_mask);
        input.pressed = findOption(tokens, "--action") == "down";
        const auto result = sessions_[session_id]->sendPointer(input);
        return result.ok() ? makeOk("input.mouse", session_id) : makeError(result.error.message);
    }

    if (tokens[1] == "text") {
        const std::string value = findOption(tokens, "--value");
        if (value.empty()) {
            return makeError("input text requires --value");
        }
        const auto result = sessions_[session_id]->sendText(value);
        return result.ok() ? makeOk("input.text", session_id) : makeError(result.error.message);
    }

    return makeError("unknown input subcommand");
}

ServiceResult SessionService::handleRecord(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        return makeError("missing record subcommand");
    }

    const std::string session_id = findOption(tokens, "--session");
    std::string error_message;
    if (!requireSession(session_id, sessions_, &error_message)) {
        return makeError(error_message);
    }

    if (tokens[1] == "start") {
        rdp::core::RecordingOptions options;
        options.outputPath = findOption(tokens, "--output");
        if (options.outputPath.empty()) {
            options.outputPath = session_id + ".mp4";
        }
        const auto result = sessions_[session_id]->startRecording(options);
        return result.ok() ? makeOk("record.start", options.outputPath) : makeError(result.error.message);
    }

    if (tokens[1] == "stop") {
        const auto result = sessions_[session_id]->stopRecording();
        return result.ok() ? makeOk("record.stop", session_id) : makeError(result.error.message);
    }

    return makeError("unknown record subcommand");
}

ServiceResult SessionService::makeOk(const std::string& action, const std::string& details) const {
    std::ostringstream output;
    output << "{"
           << "\"status\":\"ok\","
           << "\"action\":\"" << escapeJson(action) << "\","
           << "\"details\":\"" << escapeJson(details) << "\""
           << "}";
    return ServiceResult{.exit_code = 0, .stop_server = false, .payload = output.str()};
}

ServiceResult SessionService::makeError(const std::string& message) const {
    return ServiceResult{.exit_code = 1,
                         .stop_server = false,
                         .payload = std::string{"{\"status\":\"error\",\"message\":\""} +
                                    escapeJson(message) + "\"}"};
}

ServiceResult SessionService::makeSessionOpenResult(const std::string& session_id) const {
    std::ostringstream output;
    output << "{"
           << "\"status\":\"ok\","
           << "\"action\":\"session.open\","
           << "\"session_id\":\"" << escapeJson(session_id) << "\""
           << "}";
    return ServiceResult{.exit_code = 0, .stop_server = false, .payload = output.str()};
}

ServiceResult SessionService::makeSessionInfoResult(const std::string& session_id,
                                                    const rdp::core::SessionSnapshot& snapshot) const {
    std::ostringstream output;
    output << "{"
           << "\"status\":\"ok\","
           << "\"action\":\"session.info\","
           << "\"session_id\":\"" << escapeJson(session_id) << "\","
           << "\"state\":" << static_cast<int>(snapshot.state) << ","
           << "\"uses_native_backend\":" << (snapshot.usesNativeBackend ? "true" : "false") << ","
           << "\"recording\":" << (snapshot.recording ? "true" : "false") << ","
           << "\"frame_update_count\":" << snapshot.frameUpdateCount << ","
           << "\"last_frame_timestamp_ms\":" << snapshot.lastFrameTimestampMs << ","
           << "\"width\":" << snapshot.width << ","
           << "\"height\":" << snapshot.height << ","
           << "\"key_events\":" << snapshot.inputStats.keyEvents << ","
           << "\"pointer_events\":" << snapshot.inputStats.pointerEvents
           << "}";
    return ServiceResult{.exit_code = 0, .stop_server = false, .payload = output.str()};
}

ServiceResult SessionService::makeCaptureResult(const std::string& session_id, const std::string& output_path,
                                                std::uint32_t width, std::uint32_t height) const {
    std::ostringstream output;
    output << "{"
           << "\"status\":\"ok\","
           << "\"action\":\"frame.capture\","
           << "\"session_id\":\"" << escapeJson(session_id) << "\","
           << "\"output\":\"" << escapeJson(output_path) << "\","
           << "\"width\":" << width << ","
           << "\"height\":" << height
           << "}";
    return ServiceResult{.exit_code = 0, .stop_server = false, .payload = output.str()};
}

std::string SessionService::escapeJson(const std::string& value) {
    std::string result;
    result.reserve(value.size());
    for (const char ch : value) {
        switch (ch) {
            case '\\': result += "\\\\"; break;
            case '"': result += "\\\""; break;
            case '\n': result += "\\n"; break;
            default: result.push_back(ch); break;
        }
    }
    return result;
}

std::string SessionService::findOption(const std::vector<std::string>& tokens, const std::string& name) {
    for (std::size_t index = 0; index + 1 < tokens.size(); ++index) {
        if (tokens[index] == name) {
            return tokens[index + 1];
        }
    }
    return {};
}

std::uint16_t SessionService::parsePort(const std::string& value, std::uint16_t fallback) {
    if (value.empty()) {
        return fallback;
    }
    const long parsed = std::strtol(value.c_str(), nullptr, 10);
    if (parsed <= 0 || parsed > 65535) {
        return fallback;
    }
    return static_cast<std::uint16_t>(parsed);
}

bool SessionService::parseInteger(const std::string& value, int* parsed) {
    if (value.empty() || parsed == nullptr) {
        return false;
    }

    char* end = nullptr;
    const long result = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0') {
        return false;
    }
    *parsed = static_cast<int>(result);
    return true;
}

bool SessionService::requireSession(
    const std::string& session_id,
    const std::unordered_map<std::string, std::unique_ptr<rdp::core::Session>>& sessions,
    std::string* error_message) {
    if (session_id.empty()) {
        *error_message = "--session is required";
        return false;
    }

    if (sessions.find(session_id) == sessions.end()) {
        *error_message = "unknown session";
        return false;
    }

    return true;
}

std::string SessionService::allocateSessionId() {
    std::ostringstream output;
    output << "session-" << next_session_id_++;
    return output.str();
}

}  // namespace rdpcd
