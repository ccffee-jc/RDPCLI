#include "tcp_server.hpp"

#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace rdpcd {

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

SocketHandle CreateListeningSocket(const std::string& host, int port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    addrinfo* result = nullptr;
    const std::string port_text = std::to_string(port);
    if (getaddrinfo(host.c_str(), port_text.c_str(), &hints, &result) != 0) {
        return kInvalidSocket;
    }

    SocketHandle listening_socket = kInvalidSocket;
    for (addrinfo* candidate = result; candidate != nullptr; candidate = candidate->ai_next) {
        listening_socket = socket(candidate->ai_family, candidate->ai_socktype, candidate->ai_protocol);
        if (listening_socket == kInvalidSocket) {
            continue;
        }

        int reuse = 1;
        setsockopt(listening_socket, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        if (bind(listening_socket, candidate->ai_addr, static_cast<int>(candidate->ai_addrlen)) == 0 &&
            listen(listening_socket, 8) == 0) {
            break;
        }

        CloseSocket(listening_socket);
        listening_socket = kInvalidSocket;
    }

    freeaddrinfo(result);
    return listening_socket;
}

}  // namespace

int TcpServer::serve(const DaemonOptions& options, SessionService* service) const {
    if (service == nullptr) {
        std::cerr << "{\"status\":\"error\",\"message\":\"missing service\"}" << std::endl;
        return 1;
    }

    SocketRuntime runtime;
    if (!runtime.initialized) {
        std::cerr << "{\"status\":\"error\",\"message\":\"socket runtime init failed\"}" << std::endl;
        return 1;
    }

    SocketHandle listening_socket = CreateListeningSocket(options.host, options.port);
    if (listening_socket == kInvalidSocket) {
        std::cerr << "{\"status\":\"error\",\"message\":\"failed to bind daemon socket\"}" << std::endl;
        return 1;
    }

    std::cout << startupMessage(options) << std::endl;

    bool running = true;
    while (running) {
        SocketHandle client_socket = accept(listening_socket, nullptr, nullptr);
        if (client_socket == kInvalidSocket) {
            break;
        }

        const std::string request = ReceiveAll(client_socket);
        const auto tokens = decodeTokens(request);
        const auto result = service->handleTokens(tokens);
        SendAll(client_socket, result.payload);
        CloseSocket(client_socket);

        if (result.stop_server) {
            running = false;
        }
    }

    CloseSocket(listening_socket);
    return 0;
}

std::vector<std::string> TcpServer::decodeTokens(const std::string& payload) {
    std::vector<std::string> tokens;
    std::string current;
    for (const char ch : payload) {
        if (ch == '\0') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(ch);
    }

    if (!current.empty()) {
        tokens.push_back(current);
    }

    return tokens;
}

std::string TcpServer::startupMessage(const DaemonOptions& options) {
    std::ostringstream output;
    output << "{"
           << "\"status\":\"ok\","
           << "\"mode\":\"daemon\","
           << "\"listen\":{"
           << "\"host\":\"" << options.host << "\","
           << "\"port\":" << options.port << "},"
           << "\"config_path\":\"" << options.config_path << "\","
           << "\"verbose\":" << (options.verbose ? "true" : "false")
           << "}";
    return output.str();
}

}  // namespace rdpcd
