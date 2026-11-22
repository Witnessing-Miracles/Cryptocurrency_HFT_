#include <optional>

std::optional<HttpResponse> fetch_snapshot_with_retries(
    const std::string &url,
    int max_attempts,
    long timeout_seconds) {
    for (int attempt = 1; attempt <= max_attempts; ++attempt) {
        std::cerr << "Attempt " << attempt << "/" << max_attempts << "\n";

        const auto response = fetch_snapshot_once(url, timeout_seconds);
        if (response && response->status_code == 200) {
            std::cerr << "Request succeeded\n";
            return reponse;
        }

        if (!response) {
            if(!shoule_retry(0, CURLE_COULDNT_CONNECT)) {
                std::cerr << "Failure is not retryable\n";
                return std::nullopt;
            } 
        } else {
            std::cerr << "HTTP error: status=" << response->status_code << "\n";

            if (!should_retry(response->status_code, CURLE_OK)) {
                std::cerr << "Failure is not retryable\n";
                return std::nullopt;
            }
        }

        if (attempt == max_attempts) {
            std::cerr << "Retry budget exhausted\n";
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool level_is_valid(const json& level, std::string_view side, std::size_t index) {
    if (!level.is_array()) {
        std::cerr << side << "[" << index << "] must be an array\n";
        return false;
    }

    if (level.size() != 2) {
        std::cerr << side << "[" << index << "] must contain exactly two elements\n";
        return false;
    }

    if (!level[0].is_string() || !level[1].is_string()) {
        std::cerr << side << "[" << index << "] must store price and quantity as strings\n";
        return false;
    }

    return true;
}

std::optional<SnapshotSummary> validate_snapshot(const json& snapshot) {
    if (!snapshot.is_object()) {
        std::cerr << "Snapshot root must be an object\n";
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

    const auto &bids = snapshot["bids"];
    const auto &asks = snapshot["asks"];

    for (std::size_t index = 0; index < bids.size(); ++index) {
        if (!level_is_valid(bids[index], "bids", index)) {
            return std::nullopt;
        }
    }

    for (std::size_t index = 0; index < asks.size(); ++index) {
        if (!level_is_valid(asks[index], "asks", index)) {
            return std::nullopt;
        }
    }

    return SnapshotSummary{
        .last_update_id = snapshot["lastUpdateId"].get<std::uint64_t>(),
        .bid_levels = bids.size(),
        .ask_levels = asks.size(),
    };
}

int main() {
    const std::string url = "https://api.binance.com/api/v3/depth?symbol=BTCUSDT&limit=5";

    constexpr int max_attempts = 3;
    constexpr long timeout_seconds = 10;

    curl_global_init(CURL_GLOBAL_DEFAULT);

    const auto http_response =
        fetch_snapshot_with_retries(url, max_attempts, timeout_seconds);
    if (!http_response) {
        curl_global_cleanup();
        return 1;
    }

    try {
        const auto snapshot = json::parse(http_response->body);
        const auto summary = validate_snapshot(snapshot);
        if (!summary) {
            curl_global_cleanup();
            return 1;
        }

        std::cout << "HTTP status: " << http_response->status_code << "\n";
        std::cout << "Validated snapshot successfully\n";
        std::cout << "lastUpdateId: " << summary->last_update_id << "\n";
        std::cout << "bids: " << summary->bid_levels << " levels\n";
        std::cout << "asks: " << summary->ask_levels << " levels\n";
    } catch (const json::parse_error &e) {
        std::cerr << "JSON parse error: " << e.what() << "\n";
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();
    return 0;
}