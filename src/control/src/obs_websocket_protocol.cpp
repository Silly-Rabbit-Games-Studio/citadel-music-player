#include "rabbitstudio/control/obs_websocket_protocol.hpp"

#include <array>
#include <cctype>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace rabbitstudio::obs_websocket {
namespace {

constexpr std::string_view kWebSocketGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

std::uint32_t rotate_left(std::uint32_t value, unsigned count) {
    return (value << count) | (value >> (32u - count));
}

std::array<std::uint8_t, 20> sha1(std::string_view input) {
    std::vector<std::uint8_t> message(input.begin(), input.end());
    const auto bit_length = static_cast<std::uint64_t>(message.size()) * 8u;
    message.push_back(0x80u);
    while ((message.size() % 64u) != 56u) {
        message.push_back(0u);
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        message.push_back(static_cast<std::uint8_t>((bit_length >> shift) & 0xffu));
    }

    std::uint32_t h0 = 0x67452301u;
    std::uint32_t h1 = 0xefcdab89u;
    std::uint32_t h2 = 0x98badcfeu;
    std::uint32_t h3 = 0x10325476u;
    std::uint32_t h4 = 0xc3d2e1f0u;

    for (std::size_t offset = 0; offset < message.size(); offset += 64u) {
        std::array<std::uint32_t, 80> words{};
        for (std::size_t index = 0; index < 16u; ++index) {
            const auto position = offset + index * 4u;
            words[index] = (static_cast<std::uint32_t>(message[position]) << 24u) |
                           (static_cast<std::uint32_t>(message[position + 1u]) << 16u) |
                           (static_cast<std::uint32_t>(message[position + 2u]) << 8u) |
                           static_cast<std::uint32_t>(message[position + 3u]);
        }
        for (std::size_t index = 16u; index < words.size(); ++index) {
            words[index] = rotate_left(words[index - 3u] ^ words[index - 8u] ^ words[index - 14u] ^ words[index - 16u], 1u);
        }

        std::uint32_t a = h0;
        std::uint32_t b = h1;
        std::uint32_t c = h2;
        std::uint32_t d = h3;
        std::uint32_t e = h4;
        for (std::size_t index = 0; index < words.size(); ++index) {
            std::uint32_t function = 0;
            std::uint32_t constant = 0;
            if (index < 20u) {
                function = (b & c) | ((~b) & d);
                constant = 0x5a827999u;
            } else if (index < 40u) {
                function = b ^ c ^ d;
                constant = 0x6ed9eba1u;
            } else if (index < 60u) {
                function = (b & c) | (b & d) | (c & d);
                constant = 0x8f1bbcdcu;
            } else {
                function = b ^ c ^ d;
                constant = 0xca62c1d6u;
            }
            const auto temporary = rotate_left(a, 5u) + function + e + constant + words[index];
            e = d;
            d = c;
            c = rotate_left(b, 30u);
            b = a;
            a = temporary;
        }

        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    const std::array<std::uint32_t, 5> words{h0, h1, h2, h3, h4};
    std::array<std::uint8_t, 20> digest{};
    for (std::size_t index = 0; index < words.size(); ++index) {
        digest[index * 4u] = static_cast<std::uint8_t>((words[index] >> 24u) & 0xffu);
        digest[index * 4u + 1u] = static_cast<std::uint8_t>((words[index] >> 16u) & 0xffu);
        digest[index * 4u + 2u] = static_cast<std::uint8_t>((words[index] >> 8u) & 0xffu);
        digest[index * 4u + 3u] = static_cast<std::uint8_t>(words[index] & 0xffu);
    }
    return digest;
}

std::string base64(std::span<const std::uint8_t> bytes) {
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string output;
    output.reserve((bytes.size() + 2u) / 3u * 4u);
    for (std::size_t index = 0; index < bytes.size(); index += 3u) {
        const auto first = bytes[index];
        const auto second = index + 1u < bytes.size() ? bytes[index + 1u] : 0u;
        const auto third = index + 2u < bytes.size() ? bytes[index + 2u] : 0u;
        output.push_back(alphabet[(first >> 2u) & 0x3fu]);
        output.push_back(alphabet[((first & 0x3u) << 4u) | ((second >> 4u) & 0xfu)]);
        output.push_back(index + 1u < bytes.size() ? alphabet[((second & 0xfu) << 2u) | ((third >> 6u) & 0x3u)] : '=');
        output.push_back(index + 2u < bytes.size() ? alphabet[third & 0x3fu] : '=');
    }
    return output;
}

std::size_t find_field(std::string_view json, std::string_view field) {
    const std::string needle = std::string{"\""} + std::string{field} + "\"";
    return json.find(needle);
}

std::size_t skip_space(std::string_view json, std::size_t position) {
    while (position < json.size() && std::isspace(static_cast<unsigned char>(json[position])) != 0) {
        ++position;
    }
    return position;
}

std::optional<std::int64_t> number_field(std::string_view json, std::string_view field) {
    const auto field_position = find_field(json, field);
    if (field_position == std::string_view::npos) {
        return std::nullopt;
    }
    auto position = skip_space(json, field_position + field.size() + 2u);
    if (position >= json.size() || json[position] != ':') {
        return std::nullopt;
    }
    position = skip_space(json, position + 1u);
    bool negative = false;
    if (position < json.size() && json[position] == '-') {
        negative = true;
        ++position;
    }
    if (position >= json.size() || std::isdigit(static_cast<unsigned char>(json[position])) == 0) {
        return std::nullopt;
    }
    std::int64_t value = 0;
    while (position < json.size() && std::isdigit(static_cast<unsigned char>(json[position])) != 0) {
        const auto digit = static_cast<std::int64_t>(json[position] - '0');
        if (value > (std::numeric_limits<std::int64_t>::max() - digit) / 10) {
            return std::nullopt;
        }
        value = value * 10 + digit;
        ++position;
    }
    return negative ? -value : value;
}

std::optional<std::string> string_field(std::string_view json, std::string_view field) {
    const auto field_position = find_field(json, field);
    if (field_position == std::string_view::npos) {
        return std::nullopt;
    }
    auto position = skip_space(json, field_position + field.size() + 2u);
    if (position >= json.size() || json[position] != ':') {
        return std::nullopt;
    }
    position = skip_space(json, position + 1u);
    if (position >= json.size() || json[position] != '"') {
        return std::nullopt;
    }
    ++position;
    std::string value;
    while (position < json.size()) {
        const auto character = json[position++];
        if (character == '"') {
            return value;
        }
        if (character != '\\' || position >= json.size()) {
            value.push_back(character);
            continue;
        }
        const auto escaped = json[position++];
        switch (escaped) {
        case '"': value.push_back('"'); break;
        case '\\': value.push_back('\\'); break;
        case '/': value.push_back('/'); break;
        case 'b': value.push_back('\b'); break;
        case 'f': value.push_back('\f'); break;
        case 'n': value.push_back('\n'); break;
        case 'r': value.push_back('\r'); break;
        case 't': value.push_back('\t'); break;
        default: return std::nullopt;
        }
    }
    return std::nullopt;
}

}  // namespace

std::string accept_key(std::string_view client_key) {
    const auto input = std::string{client_key} + std::string{kWebSocketGuid};
    const auto digest = sha1(input);
    return base64(digest);
}

std::optional<Message> parse_message(std::string_view json) {
    const auto op = number_field(json, "op");
    if (!op.has_value() || *op < 0 || *op > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }

    Message message;
    message.op = static_cast<int>(*op);
    if (const auto rpc_version = number_field(json, "rpcVersion"); rpc_version.has_value() && *rpc_version >= 0) {
        message.rpc_version = static_cast<std::uint32_t>(*rpc_version);
    }
    if (const auto request_type = string_field(json, "requestType"); request_type.has_value()) {
        message.request_type = *request_type;
    }
    if (const auto request_id = string_field(json, "requestId"); request_id.has_value()) {
        message.request_id = *request_id;
    }
    return message;
}

std::string json_escape(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (const auto character : value) {
        switch (character) {
        case '"': escaped += "\\\""; break;
        case '\\': escaped += "\\\\"; break;
        case '\b': escaped += "\\b"; break;
        case '\f': escaped += "\\f"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped.push_back(character); break;
        }
    }
    return escaped;
}

std::string hello_message() {
    return R"({"op":0,"d":{"obsWebSocketVersion":"5.0.0","rpcVersion":1}})";
}

std::string identified_message() {
    return R"({"op":2,"d":{"negotiatedRpcVersion":1}})";
}

std::string request_response(std::string_view request_type,
                             std::string_view request_id,
                             bool success,
                             std::uint32_t code,
                             std::string_view comment,
                             std::string_view response_data_json) {
    const auto data = response_data_json.empty() ? std::string_view{"{}"} : response_data_json;
    std::string response = R"({"op":7,"d":{"requestType":")";
    response += json_escape(request_type);
    response += R"(","requestId":")";
    response += json_escape(request_id);
    response += R"(","requestStatus":{"result":)";
    response += success ? "true" : "false";
    response += R"(,"code":)";
    response += std::to_string(code);
    if (!comment.empty()) {
        response += R"(,"comment":")";
        response += json_escape(comment);
        response += '"';
    }
    response += R"(},"responseData":)";
    response += data;
    response += "}}";
    return response;
}

}  // namespace rabbitstudio::obs_websocket
