#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace rabbitstudio::obs_websocket {

struct Message {
    int op{-1};
    std::uint32_t rpc_version{0};
    std::string request_type;
    std::string request_id;
};

std::string accept_key(std::string_view client_key);
std::optional<Message> parse_message(std::string_view json);
std::string hello_message();
std::string identified_message();
std::string request_response(std::string_view request_type,
                             std::string_view request_id,
                             bool success,
                             std::uint32_t code,
                             std::string_view comment,
                             std::string_view response_data_json);
std::string json_escape(std::string_view value);

}  // namespace rabbitstudio::obs_websocket
