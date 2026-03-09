#include "daemon_client.hpp"

#include <string>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace rdpctl {

namespace {

#if defined(_WIN32)
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

struct SocketRuntime {
    SocketRuntime() {
#if defined(_WIN32)
        WSADATA data;
        initialized = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
        initialized = true;
#endif
    }

    ~SocketRuntime() {
#if defined(_WIN32)
        if (initialized) {
            WSACleanup();
        }
#endif
    }

    bool initialized{false};
};

void CloseSocket(SocketHandle socket_handle) {
    if (socket_handle == kInvalidSocket) {
        return;
    }
#if defined(_WIN32)
    closesocket(socket_handle);
#else
    close(socket_handle);
#endif
}

SocketHandle ConnectToServer(const std::string& host, int port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &result) != 0) {
        return kInvalidSocket;
    }

    SocketHandle socket_handle = kInvalidSocket;
    for (addrinfo* candidate = result; candidate != nullptr; candidate = candidate->ai_next) {
        socket_handle = socket(candidate->ai_family, candidate->ai_socktype, candidate->ai_protocol);
        if (socket_handle == kInvalidSocket) {
            continue;
        }

        if (connect(socket_handle, candidate->ai_addr, static_cast<int>(candidate->ai_addrlen)) == 0) {
            break;
        }

        CloseSocket(socket_handle);
        socket_handle = kInvalidSocket;
    }

    freeaddrinfo(result);
    return socket_handle;
}

bool SendAll(SocketHandle socket_handle, const std::string& payload) {
    std::size_t offset = 0;
    while (offset < payload.size()) {
        const auto sent = send(socket_handle, payload.data() + offset,
                               static_cast<int>(payload.size() - offset), 0);
        if (sent <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(sent);
    }
    return true;
}

std::string ReceiveAll(SocketHandle socket_handle) {
    std::string payload;
    char buffer[1024];
    while (true) {
        const auto received = recv(socket_handle, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            break;
        }
        payload.append(buffer, static_cast<std::size_t>(received));
    }
    return payload;
}

std::string EncodeTokens(const std::vector<std::string>& tokens) {
    std::string payload;
    for (const auto& token : tokens) {
        payload.append(token);
        payload.push_back('\0');
    }
    return payload;
}

}  // namespace

DispatchResult DaemonClient::send(const std::string& host, int port, const std::vector<std::string>& tokens) const {
    SocketRuntime runtime;
    if (!runtime.initialized) {
        return DispatchResult{.exit_code = 1, .payload = "{\"status\":\"error\",\"message\":\"socket runtime init failed\"}"};
    }

    SocketHandle socket_handle = ConnectToServer(host, port);
    if (socket_handle == kInvalidSocket) {
        return DispatchResult{.exit_code = 1, .payload = "{\"status\":\"error\",\"message\":\"failed to connect to daemon\"}"};
    }

    const std::string payload = EncodeTokens(tokens);
    if (!SendAll(socket_handle, payload)) {
        CloseSocket(socket_handle);
        return DispatchResult{.exit_code = 1, .payload = "{\"status\":\"error\",\"message\":\"failed to send request\"}"};
    }

#if defined(_WIN32)
    shutdown(socket_handle, SD_SEND);
#else
    shutdown(socket_handle, SHUT_WR);
#endif

    const std::string response = ReceiveAll(socket_handle);
    CloseSocket(socket_handle);
    if (response.empty()) {
        return DispatchResult{.exit_code = 1, .payload = "{\"status\":\"error\",\"message\":\"empty response from daemon\"}"};
    }

    const bool success = response.find("\"status\":\"ok\"") != std::string::npos;
    return DispatchResult{.exit_code = success ? 0 : 1, .payload = response};
}

}  // namespace rdpctl
