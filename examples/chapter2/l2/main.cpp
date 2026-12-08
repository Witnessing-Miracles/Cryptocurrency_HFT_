#include <uWS/uWS.h>

#include <iostream>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

enum class MessageType {
    SubscriptionAck,
    TradeEvent,
    ErrorEvent,
    Unknown
};

MessageType classify_message(const json& msg) {
    if (msg.contains("result") && msg.contains("id")) {
        return MessageType::SubscriptionAck;
    }

    if (msg.value("e", "") == "trade") {
        return MessageType::TradeEvent;
    }

    if (msg.contains("code") && msg.contains("msg")) {
        return MessageType::ErrorEvent;
    }

    return MessageType::Unknown;
}

void handle_subscription_ack(const json& msg) {
    const int id = msg.value("id", -1);
    const std::string result = (msg.contains("result") && msg["result"].is_null())
        ? "null"
        : msg.value("result", std::string("unknown"));
    std::cout << "type=subscription_ack id=" << id << " result=" << result << '\n';
}

void handle_trade_event(const json& msg) {
    const std::string symbol = msg.value("s", "");
    const long long trade_id = msg.value("t", -1LL);
    const std::string price = msg.value("p", "");
    const std::string quantity = msg.value("q", "");
    const bool buyer_is_maker = msg.value("m", false);

    std::cout << "type=trade_event"
              << " symbol=" << symbol
              << " trade_id=" << trade_id
              << " price=" << price
              << " qty=" << quantity
              << " buyer_is_maker=" << (buyer_is_maker ? "true" : "false")
              << '\n';
}

void handle_error_event(const json& msg) {
    const int code = msg.value("code", 0);
    const std::string reason = msg.value("msg", "");
    std::cerr << "type=error_event code=" << code << " msg=" << reason << '\n';
}

void handle_unknown_event(const json& msg) {
    std::cout << "type=unknown payload=" << msg.dump() << '\n';
}

void handle_incoming_frame(char* message, size_t length) {
    try {
        const json msg = json::parse(message, message + length);
        const MessageType type = classify_message(msg);

        switch (type) {
            case MessageType::SubscriptionAck:
                handle_subscription_ack(msg);
                break;
            case MessageType::TradeEvent:
                handle_trade_event(msg);
                break;
            case MessageType::ErrorEvent:
                handle_error_event(msg);
                break;
            default:
                handle_unknown_event(msg);
                break;
        }
    } catch (const json::parse_error& ex) {
        std::cerr << "type=parse_error detail=" << ex.what() << '\n';
    }
}

int main() {
    const std::string ws_url = "wss://stream.binance.com:9443/ws";
    const std::string subscribe_payload =
        R"({"method":"SUBSCRIBE","params":["btcusdt@trade"],"id":1})";

    uWS::Hub hub;

    hub.onConnection([&subscribe_payload](uWS::WebSocket<uWS::CLIENT>* ws, uWS::HttpRequest) {
        std::cout << "Connected\n";
        ws->send(subscribe_payload.c_str(), subscribe_payload.size(), uWS::OpCode::TEXT);
        std::cout << "Sent SUBSCRIBE for btcusdt@trade\n";
    });

    hub.onMessage([](uWS::WebSocket<uWS::CLIENT>* /*ws*/, char* message, size_t length, uWS::OpCode) {
        handle_incoming_frame(message, length);
    });

    hub.onDisconnection([](uWS::WebSocket<uWS::CLIENT>* /*ws*/, int code, char* reason, size_t length) {
        std::cerr << "Disconnected: code=" << code;
        if (length > 0 && reason != nullptr) {
            std::cerr << " reason=";
            std::cerr.write(reason, static_cast<std::streamsize>(length));
        }
        std::cerr << '\n';
    });

    hub.onError([](void*) {
        std::cerr << "WebSocket error\n";
    });

    hub.connect(ws_url, nullptr);
    hub.run();
    return 0;