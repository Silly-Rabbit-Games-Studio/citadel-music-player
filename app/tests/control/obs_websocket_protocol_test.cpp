#include <gtest/gtest.h>

#include "rabbitstudio/control/obs_websocket_protocol.hpp"

namespace rabbitstudio::obs_websocket {
namespace {

TEST(ObsWebSocketProtocolTest, BuildsTheRfc6455AcceptKey) {
    EXPECT_EQ(accept_key("dGhlIHNhbXBsZSBub25jZQ=="), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
}

TEST(ObsWebSocketProtocolTest, ParsesIdentifyMessage) {
    const auto message = parse_message(R"({"op":1,"d":{"rpcVersion":1}})");

    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->op, 1);
    EXPECT_EQ(message->rpc_version, 1);
    EXPECT_TRUE(message->request_type.empty());
}

TEST(ObsWebSocketProtocolTest, ParsesRequestMessageFields) {
    const auto message = parse_message(
        R"({"op":6,"d":{"requestType":"StartRecord","requestId":"helper-1","requestData":{}}})");

    ASSERT_TRUE(message.has_value());
    EXPECT_EQ(message->op, 6);
    EXPECT_EQ(message->request_type, "StartRecord");
    EXPECT_EQ(message->request_id, "helper-1");
}

TEST(ObsWebSocketProtocolTest, EmitsTheV5HelloAndIdentifiedMessages) {
    EXPECT_EQ(hello_message(), R"({"op":0,"d":{"obsWebSocketVersion":"5.0.0","rpcVersion":1}})");
    EXPECT_EQ(identified_message(), R"({"op":2,"d":{"negotiatedRpcVersion":1}})");
}

TEST(ObsWebSocketProtocolTest, EmitsSuccessfulRequestResponseWithData) {
    const auto response = request_response(
        "GetRecordStatus", "helper-2", true, 100, {}, R"({"outputActive":true})");

    EXPECT_EQ(response,
              R"({"op":7,"d":{"requestType":"GetRecordStatus","requestId":"helper-2","requestStatus":{"result":true,"code":100},"responseData":{"outputActive":true}}})");
}

}  // namespace
}  // namespace rabbitstudio::obs_websocket
