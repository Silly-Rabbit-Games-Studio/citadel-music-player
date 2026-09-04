#include "rabbitstudio/control/obs_websocket_server.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "rabbitstudio/control/obs_websocket_protocol.hpp"

#if defined(_WIN32)
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace rabbitstudio {
namespace {

#if defined(_WIN32)
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

void close_socket(SocketHandle socket) noexcept {
    if (socket == kInvalidSocket) {
        return;
    }
#if defined(_WIN32)
    (void)closesocket(socket);
#else
    (void)::close(socket);
#endif
}

void shutdown_socket(SocketHandle socket) noexcept {
    if (socket == kInvalidSocket) {
        return;
    }
#if defined(_WIN32)
    (void)::shutdown(socket, SD_BOTH);
#else
    (void)::shutdown(socket, SHUT_RDWR);
#endif
}

int last_socket_error() noexcept {
#if defined(_WIN32)
    return WSAGetLastError();
#else
    return errno;
#endif
}

Error socket_error(std::string_view operation) {
    return Error{ErrorCode::Io, std::string{operation} + " failed with socket error " + std::to_string(last_socket_error())};
}

bool send_all(SocketHandle socket, const std::byte* data, std::size_t size) {
    while (size > 0) {
        const auto chunk = static_cast<int>(std::min<std::size_t>(size, 16u * 1024u));
        const auto sent = ::send(socket, reinterpret_cast<const char*>(data), chunk, 0);
        if (sent <= 0) {
            return false;
        }
        data += sent;
        size -= static_cast<std::size_t>(sent);
    }
    return true;
}

bool send_all(SocketHandle socket, std::string_view data) {
    return send_all(socket, reinterpret_cast<const std::byte*>(data.data()), data.size());
}

bool receive_exact(SocketHandle socket, std::byte* data, std::size_t size) {
    while (size > 0) {
        const auto received = ::recv(socket, reinterpret_cast<char*>(data), static_cast<int>(std::min<std::size_t>(size, 16u * 1024u)), 0);
        if (received <= 0) {
            return false;
        }
        data += received;
        size -= static_cast<std::size_t>(received);
    }
    return true;
}

bool send_frame(SocketHandle socket, std::uint8_t opcode, std::string_view payload) {
    std::vector<std::byte> frame;
    frame.reserve(payload.size() + 10u);
    frame.push_back(std::byte{static_cast<unsigned char>(0x80u | opcode)});
    if (payload.size() <= 125u) {
        frame.push_back(std::byte{static_cast<unsigned char>(payload.size())});
    } else if (payload.size() <= std::numeric_limits<std::uint16_t>::max()) {
        frame.push_back(std::byte{126u});
        frame.push_back(std::byte{static_cast<unsigned char>((payload.size() >> 8u) & 0xffu)});
        frame.push_back(std::byte{static_cast<unsigned char>(payload.size() & 0xffu)});
    } else {
        frame.push_back(std::byte{127u});
        const auto length = static_cast<std::uint64_t>(payload.size());
        for (int shift = 56; shift >= 0; shift -= 8) {
            frame.push_back(std::byte{static_cast<unsigned char>((length >> shift) & 0xffu)});
        }
    }
    const auto offset = frame.size();
    frame.resize(offset + payload.size());
    std::memcpy(frame.data() + offset, payload.data(), payload.size());
    return send_all(socket, frame.data(), frame.size());
}

bool read_frame(SocketHandle socket, std::uint8_t& opcode, std::string& payload) {
    std::array<std::byte, 2> header{};
    if (!receive_exact(socket, header.data(), header.size())) {
        return false;
    }
    const auto first = std::to_integer<std::uint8_t>(header[0]);
    const auto second = std::to_integer<std::uint8_t>(header[1]);
    if ((first & 0x80u) == 0u || (second & 0x80u) == 0u) {
        return false;
    }
    opcode = first & 0x0fu;
    std::uint64_t length = second & 0x7fu;
    if (length == 126u) {
        std::array<std::byte, 2> extended{};
        if (!receive_exact(socket, extended.data(), extended.size())) {
            return false;
        }
        length = (static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(extended[0])) << 8u) |
                 static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(extended[1]));
    } else if (length == 127u) {
        std::array<std::byte, 8> extended{};
        if (!receive_exact(socket, extended.data(), extended.size())) {
            return false;
        }
        length = 0;
        for (const auto byte : extended) {
            if ((length >> 56u) != 0u) {
                return false;
            }
            length = (length << 8u) | std::to_integer<std::uint8_t>(byte);
        }
    }
    if (length > 1024u * 1024u || length > std::numeric_limits<std::size_t>::max()) {
        return false;
    }

    std::array<std::byte, 4> mask{};
    if (!receive_exact(socket, mask.data(), mask.size())) {
        return false;
    }
    std::vector<std::byte> data(static_cast<std::size_t>(length));
    if (!data.empty() && !receive_exact(socket, data.data(), data.size())) {
        return false;
    }
    for (std::size_t index = 0; index < data.size(); ++index) {
        data[index] ^= mask[index % mask.size()];
    }
    payload.assign(reinterpret_cast<const char*>(data.data()), data.size());
    return true;
}

std::string header_value(std::string_view headers, std::string_view name) {
    std::size_t line_start = 0;
    while (line_start < headers.size()) {
        const auto line_end = headers.find("\r\n", line_start);
        const auto line = headers.substr(line_start, line_end == std::string_view::npos ? headers.size() - line_start : line_end - line_start);
        const auto colon = line.find(':');
        if (colon != std::string_view::npos) {
            std::size_t value_start = colon + 1u;
            while (value_start < line.size() && std::isspace(static_cast<unsigned char>(line[value_start])) != 0) {
                ++value_start;
            }
            auto value_end = line.size();
            while (value_end > value_start && std::isspace(static_cast<unsigned char>(line[value_end - 1u])) != 0) {
                --value_end;
            }
            const auto header_name = line.substr(0, colon);
            if (header_name.size() == name.size() && std::equal(header_name.begin(), header_name.end(), name.begin(), [](char left, char right) {
                    return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right));
                })) {
                return std::string{line.substr(value_start, value_end - value_start)};
            }
        }
        if (line_end == std::string_view::npos) {
            break;
        }
        line_start = line_end + 2u;
    }
    return {};
}

}  // namespace

struct LocalObsWebSocketServer::Impl {
    explicit Impl(ObsRequestHandler request_handler) : handler(std::move(request_handler)) {}

    ObsRequestHandler handler;
    std::atomic<bool> stopping{false};
    std::atomic<bool> is_running{false};
    std::uint16_t bound_port{0};
    std::mutex socket_mutex;
    SocketHandle listener{kInvalidSocket};
    SocketHandle active_client{kInvalidSocket};
    std::thread thread;
#if defined(_WIN32)
    bool winsock_started{false};
#endif

    bool send_text(SocketHandle client, std::string_view message) {
        return send_frame(client, 0x1u, message);
    }

    bool handshake(SocketHandle client) {
        std::string request;
        std::array<char, 4096> buffer{};
        while (request.find("\r\n\r\n") == std::string::npos && request.size() < 16u * 1024u) {
            const auto received = ::recv(client, buffer.data(), static_cast<int>(buffer.size()), 0);
            if (received <= 0) {
                return false;
            }
            request.append(buffer.data(), static_cast<std::size_t>(received));
        }
        const auto key = header_value(request, "Sec-WebSocket-Key");
        if (key.empty() || request.find("GET ") != 0u) {
            return false;
        }

        const auto response = std::string{"HTTP/1.1 101 Switching Protocols\r\n"} +
                              "Upgrade: websocket\r\n" +
                              "Connection: Upgrade\r\n" +
                              "Sec-WebSocket-Accept: " + obs_websocket::accept_key(key) + "\r\n\r\n";
        return send_all(client, response);
    }

    void client_loop(SocketHandle client) {
        if (!handshake(client) || !send_text(client, obs_websocket::hello_message())) {
            return;
        }

        bool identified = false;
        while (!stopping.load(std::memory_order_acquire)) {
            std::uint8_t opcode = 0;
            std::string payload;
            if (!read_frame(client, opcode, payload)) {
                return;
            }
            if (opcode == 0x8u) {
                (void)send_frame(client, 0x8u, {});
                return;
            }
            if (opcode == 0x9u) {
                if (!send_frame(client, 0xAu, payload)) {
                    return;
                }
                continue;
            }
            if (opcode != 0x1u) {
                return;
            }

            const auto message = obs_websocket::parse_message(payload);
            if (!message.has_value()) {
                continue;
            }
            if (message->op == 1) {
                identified = true;
                if (!send_text(client, obs_websocket::identified_message())) {
                    return;
                }
                continue;
            }
            if (message->op != 6) {
                continue;
            }

            ObsRequestResult result;
            if (!identified) {
                result = ObsRequestResult{false, 400, "Client must Identify before sending requests", "{}"};
            } else if (message->request_type.empty() || message->request_id.empty()) {
                result = ObsRequestResult{false, 400, "Request type and request ID are required", "{}"};
            } else if (handler) {
                result = handler(message->request_type);
            } else {
                result = ObsRequestResult{false, 204, "No request handler is configured", "{}"};
            }

            if (!send_text(client, obs_websocket::request_response(message->request_type,
                                                                    message->request_id,
                                                                    result.success,
                                                                    result.code,
                                                                    result.comment,
                                                                    result.response_data_json))) {
                return;
            }
        }
    }

    void accept_loop() {
        while (!stopping.load(std::memory_order_acquire)) {
            SocketHandle current_listener;
            {
                std::scoped_lock lock(socket_mutex);
                current_listener = listener;
            }
            if (current_listener == kInvalidSocket) {
                break;
            }

            sockaddr_in address{};
#if defined(_WIN32)
            int address_length = sizeof(address);
#else
            socklen_t address_length = sizeof(address);
#endif
            const auto client = ::accept(current_listener, reinterpret_cast<sockaddr*>(&address), &address_length);
            if (client == kInvalidSocket) {
                if (stopping.load(std::memory_order_acquire)) {
                    break;
                }
                continue;
            }
            {
                std::scoped_lock lock(socket_mutex);
                if (stopping.load(std::memory_order_acquire)) {
                    close_socket(client);
                    break;
                }
                active_client = client;
            }
            client_loop(client);
            shutdown_socket(client);
            close_socket(client);
            {
                std::scoped_lock lock(socket_mutex);
                active_client = kInvalidSocket;
            }
        }
        is_running.store(false, std::memory_order_release);
    }
};

LocalObsWebSocketServer::LocalObsWebSocketServer(ObsRequestHandler handler)
    : impl_(std::make_unique<Impl>(std::move(handler))) {}

LocalObsWebSocketServer::~LocalObsWebSocketServer() {
    (void)stop();
}

Result<void> LocalObsWebSocketServer::start(std::uint16_t port) {
    if (impl_->is_running.load(std::memory_order_acquire)) {
        return Error{ErrorCode::InvalidArgument, "OBS WebSocket server is already running"};
    }
#if defined(_WIN32)
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return Error{ErrorCode::Unsupported, "Winsock could not be initialized"};
    }
    impl_->winsock_started = true;
#endif

    const auto listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == kInvalidSocket) {
#if defined(_WIN32)
        WSACleanup();
        impl_->winsock_started = false;
#endif
        return socket_error("socket creation");
    }
    int reuse = 1;
    (void)::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (::bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
        const auto error = socket_error("loopback bind");
        close_socket(listener);
#if defined(_WIN32)
        WSACleanup();
        impl_->winsock_started = false;
#endif
        return error;
    }
    if (::listen(listener, 1) != 0) {
        const auto error = socket_error("listen");
        close_socket(listener);
#if defined(_WIN32)
        WSACleanup();
        impl_->winsock_started = false;
#endif
        return error;
    }

    sockaddr_in bound_address{};
#if defined(_WIN32)
    int bound_length = sizeof(bound_address);
#else
    socklen_t bound_length = sizeof(bound_address);
#endif
    if (::getsockname(listener, reinterpret_cast<sockaddr*>(&bound_address), &bound_length) != 0) {
        const auto error = socket_error("reading bound port");
        close_socket(listener);
#if defined(_WIN32)
        WSACleanup();
        impl_->winsock_started = false;
#endif
        return error;
    }

    {
        std::scoped_lock lock(impl_->socket_mutex);
        impl_->listener = listener;
        impl_->active_client = kInvalidSocket;
        impl_->bound_port = ntohs(bound_address.sin_port);
    }
    impl_->stopping.store(false, std::memory_order_release);
    impl_->is_running.store(true, std::memory_order_release);
    impl_->thread = std::thread([impl = impl_.get()] { impl->accept_loop(); });
    return {};
}

Result<void> LocalObsWebSocketServer::stop() {
    if (impl_ == nullptr) {
        return {};
    }
    impl_->stopping.store(true, std::memory_order_release);
    SocketHandle listener = kInvalidSocket;
    SocketHandle active_client = kInvalidSocket;
    {
        std::scoped_lock lock(impl_->socket_mutex);
        listener = impl_->listener;
        impl_->listener = kInvalidSocket;
        active_client = impl_->active_client;
    }
    shutdown_socket(listener);
    close_socket(listener);
    shutdown_socket(active_client);
    if (impl_->thread.joinable()) {
        impl_->thread.join();
    }
    impl_->is_running.store(false, std::memory_order_release);
#if defined(_WIN32)
    if (impl_->winsock_started) {
        WSACleanup();
        impl_->winsock_started = false;
    }
#endif
    return {};
}

bool LocalObsWebSocketServer::running() const noexcept {
    return impl_ != nullptr && impl_->is_running.load(std::memory_order_acquire);
}

std::uint16_t LocalObsWebSocketServer::port() const noexcept {
    return impl_ == nullptr ? 0 : impl_->bound_port;
}

}  // namespace rabbitstudio
