#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "rdp/core/session.hpp"

namespace rdpcd {

struct ServiceResult {
    int exit_code{0};
    bool stop_server{false};
    std::string payload;
};

class SessionService {
public:
    [[nodiscard]] ServiceResult handleTokens(const std::vector<std::string>& tokens);

private:
    [[nodiscard]] ServiceResult handleDaemon(const std::vector<std::string>& tokens);
    [[nodiscard]] ServiceResult handleSession(const std::vector<std::string>& tokens);
    [[nodiscard]] ServiceResult handleCapture(const std::vector<std::string>& tokens);
    [[nodiscard]] ServiceResult handleInput(const std::vector<std::string>& tokens);
    [[nodiscard]] ServiceResult handleRecord(const std::vector<std::string>& tokens);

    [[nodiscard]] ServiceResult makeOk(const std::string& action, const std::string& details) const;
    [[nodiscard]] ServiceResult makeError(const std::string& message) const;
    [[nodiscard]] ServiceResult makeSessionOpenResult(const std::string& session_id) const;
    [[nodiscard]] ServiceResult makeSessionInfoResult(const std::string& session_id,
                                                     const rdp::core::SessionSnapshot& snapshot) const;
    [[nodiscard]] ServiceResult makeCaptureResult(const std::string& session_id, const std::string& output_path,
                                                  std::uint32_t width, std::uint32_t height) const;
    [[nodiscard]] static std::string escapeJson(const std::string& value);
    [[nodiscard]] static std::string findOption(const std::vector<std::string>& tokens, const std::string& name);
    [[nodiscard]] static std::uint16_t parsePort(const std::string& value, std::uint16_t fallback);
    [[nodiscard]] static bool parseInteger(const std::string& value, int* parsed);
    [[nodiscard]] static bool requireSession(const std::string& session_id,
                                            const std::unordered_map<std::string, std::unique_ptr<rdp::core::Session>>& sessions,
                                            std::string* error_message);
    [[nodiscard]] std::string allocateSessionId();

    std::unordered_map<std::string, std::unique_ptr<rdp::core::Session>> sessions_;
    std::uint64_t next_session_id_{1};
};

}  // namespace rdpcd
