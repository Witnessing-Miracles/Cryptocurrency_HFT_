#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

namespace {
using json = nlohmann::json;

struct HttpResponse {
    long status_code = 0;
    std::string body;
    CURLcode curl_code = CURLE_OK;
};

struct SnapshotSummary {
    std::uint64_t last_update_id;
    std::size_t bid_levels;
    std::size_t ask_levels;
};

size_t append_to_string(char *ptr, size_t size, size_t nmemb, void *userdata) {
    const size_t bytes = size * nmemb;
    auto *response = static_cast<std::string*>(userdata);
    response->append(ptr, bytes);
    return bytes;
}

HttpResponse fetch_snapshot_once(const std::string &url, long timeout_seconds) {
    HttpResponse response;

    CURL *curl = curl_easy_init();
    if (!curl) {
        response.curl_code = CURLE_FAILED_INIT;
        return response;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append_to_string);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "hft-tutorial/0.1");
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout_seconds);

    response.curl_code = curl_easy_perform(curl);
    if (response.curl_code == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status_code);
    }

    curl_easy_cleanup(curl);
    return response;
}

bool should_retry(long status_code, CURLcode curl_code) {
    if (curl_code != CURLE_OK) {
        return true;
    }

    if (status_code == 429) {
        return true;
    }
    return status_code >= 500 && status_code < 600;
}

std::optional<HttpResponse> fetch_snapshot_with_retries(
    const std::string &url, int max_attempts, long timeout_seconds) {
    for (int attempt = 1; attempt <= max_attempts; ++attempt) {
        std::cerr << "Attempt " << attempt << "/" << max_attempts << "\n";

        const HttpResponse response = fetch_snapshot_once(url, timeout_seconds);
        if (response.curl_code != CURLE_OK) {
            std::cerr << "Transport error: "
                    << curl_easy_strerror(response.curl_code) << "\n";
        } else if (response.status_code == 200) {
            std::cerr << "Request succeeded\n";
            return response;
        } else {
            std::cerr << "HTTP error: status=" << response.status_code << "\n";
        }

        if (!should_retry(response.status_code, response.curl_code)) {
            std::cerr << "Failure is not retryable\n";
            return std::nullopt;
        }

        if (attempt == max_attempts) {
            std::cerr << "Retry budget exhausted\n";
        }
    }

    return std::nullopt;
}

bool level_is_valid(const json &level, const char *side, std::size_t index) {
    if (!level.is_array()) {
        std::cerr << side << "[" << index << "] must be an array\n";
        return false;
    }

    if (level.size() != 2) {
        std::cerr << side << "[" << index << "] must exactly two values\n";
        return false;
    }

    if (!level[0].is_string() || !level[1].is_string()) {
        std::cerr << side << "[" << index << "] price and quantity must be strings\n";
        return false;
    }

    return true;
}

std::optional<SnapshotSummary> validate_snapshot(const json& snapshot) {
    if (!snapshot.is_object()) {
        std::cerr << "Snapshot must be a JSON object\n";
        return std::nullopt;
    }

    if (!snapshot.contains("lastUpdateId") ||
        !snapshot["lastUpdateId"].is_number_unsigned()) {
        std::cerr << "Missing or invalid 'lastUpdateId'\n";
        return std::nullopt;
    }

    if (!snapshot.contains("bids") || !snapshot["bids"].is_array()) {
        std::cerr << "Missing or invalid 'bids'\n";
        return std::nullopt;
    }

    if (!snapshot.contains("asks") || !snapshot["asks"].is_array()) {
        std::cerr << "Missing or invalid 'asks'\n";
        return std::nullopt;
    }

    const auto& bids = snapshot["bids"];
    const auto& asks = snapshot["asks"];

    for (std::size_t i = 0; i < bids.size(); ++i) {
        if (!level_is_valid(bids[i], "bids", i)) {
            return std::nullopt;
        }
    }

    for (std::size_t i = 0; i < asks.size(); ++i) {
        if (!level_is_valid(asks[i], "asks", i)) {
            return std::nullopt;
        }
    }

    return SnapshotSummary {
        snapshot["lastUpdateId"].get<std::uint64_t>(),
        bids.size(),
        asks.size()
    };
}

} // namespace

int main() {
    const std::string url = "https://api.binance.com/api/v3/depth?symbol=BTCUSDT&limit=5";

    const int max_attempts = 3;
    const long timeout_seconds = 10;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        std::cerr << "Failed to initialize libcurl\n";
        return 1;
    }

    const auto response = fetch_snapshot_with_retries(
        url, max_attempts, timeout_seconds);

    int result = 0;
    if (!response) {
        result = 1;
    } else {
        try {
            const json snapshot = json::parse(response->body);
            const auto summary = validate_snapshot(snapshot);

            if (!summary) {
                result = 1;
            } else {
                std::cout << "HTTP status: " << response->status_code << "\n";
                std::cout << "Validated snapshot successfully\n";
                std::cout << "lastUpdateId: " << summary->last_update_id << "\n";
                std::cout << "bids: " << summary->bid_levels << " levels\n";
                std::cout << "asks: " << summary->ask_levels << " levels\n";
            }
        } catch (const json::parse_error& error) {
            std::cerr << "JSON parse error: " << error.what() << "\n";
            result = 1;
        }
    }

    curl_global_cleanup();
    return result;
}
