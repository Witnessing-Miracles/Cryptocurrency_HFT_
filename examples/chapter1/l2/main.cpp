#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <iostream>
#include <string>

namespace {

size_t append_to_string(char* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t bytes = size * nmemb;

    auto* response = static_cast<std::string*>(userdata);
    response->append(ptr, bytes);

    return bytes;
}

} // namespace

int main() {
    const std::string url =
        "https://api.binance.com/api/v3/depth?symbol=BTCUSDT&limit=5";

    CURL* curl = curl_easy_init();
    if (!curl) {
        std::cerr << "Failed to initialize CURL\n";
        return 1;
    }

    std::string response;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_to_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "hft-tutorial/0.1");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    const CURLcode rc = curl_easy_perform(curl);
    if (rc != CURLE_OK) {
        std::cerr << "HTTP request failed: "
                  << curl_easy_strerror(rc) << "\n";
        curl_easy_cleanup(curl);
        return 1;
    }

    long status_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status_code);
    curl_easy_cleanup(curl);

    std::cout << "HTTP status: " << status_code << "\n";
    if (status_code != 200) {
        std::cerr << "Response body:\n" << response << "\n";
        return 1;
    }

    try {
        const auto snapshot = nlohmann::json::parse(response);

        const auto last_update_id = snapshot.value("lastUpdateId", uint64_t{0});
        const auto bids = snapshot.find("bids");
        const auto asks = snapshot.find("asks");

        if (bids == snapshot.end() || !bids->is_array() ||
            asks == snapshot.end() || !asks->is_array()) {
            std::cerr << "Response is missing bids or asks arrays\n";
            return 1;
        }

        std::cout << "Parsed snapshot successfully\n";
        std::cout << "lastUpdateId (0 means missing/wrong type): "
                  << last_update_id << "\n";
        std::cout << "bids: " << bids->size() << " levels\n";
        std::cout << "asks: " << asks->size() << " levels\n";

        if (bids->size() != 5 || asks->size() != 5) {
            std::cout << "Warning: expected 5 levels on each side\n";
        }
    } catch (const nlohmann::json::exception& error) {
        std::cerr << "Failed to parse snapshot JSON: " << error.what() << "\n";
        return 1;
    }

    return 0;
}
