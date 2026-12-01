#include <uWS/uWS.h>

#include <iostream>
#include <string>

int main() {
    const std::string ws_url = "wss://stream.binance.com:9443/ws";
    const std::string subscribe_payload =
        R"({"method":"SUBSCRIBE","params":["btcusdt@depth"],"id":1})";

    uWS::Hub hub;

    hub.onConnection([&subscribe_payload](uWS::WebSocket<uWS::CLIENT>* ws,
                                           uWS::HttpRequest) {
        std::cout << "Connected\n";

        ws->send(subscribe_payload.c_str(), subscribe_payload.size(),
                 uWS::OpCode::TEXT);
        std::cout << "Subscribed to btcusdt@depth\n";
    });

    hub.onMessage([](uWS::WebSocket<uWS::CLIENT>*, char* message,
                     size_t length, uWS::OpCode) {
        std::cout.write(message, static_cast<std::streamsize>(length));
        std::cout << '\n';
    });

    hub.onDisconnection([](uWS::WebSocket<uWS::CLIENT>*, int code,
                           char* message, size_t length) {
        std::cerr << "Disconnected: code=" << code;

        if (message != nullptr && length > 0) {
            std::cerr << " reason=";
            std::cerr.write(message, static_cast<std::streamsize>(length));
        }

        std::cerr << '\n';
    });

    hub.onError([](void*) {
        std::cerr << "WebSocket error\n";
    });

    hub.connect(ws_url, nullptr);
    hub.run();

    return 0;
}
