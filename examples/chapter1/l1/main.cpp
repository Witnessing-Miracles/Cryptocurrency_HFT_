#include <curl/curl.h>

#include <iostream>
#include <string>

namespace {

size_t append_to_string(char* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t bytes = size * nmemb;

    auto* response = static_cast<std::string*>(userdata);
    response->append(ptr, bytes);

    return bytes;
}

}

int main() {
    const std::string url =
        "https://api.coinbase.com/api/v3/brokerage/market/product_book?product_id=BTC-USD&limit=5";

    CURL* curl = curl_easy_init();
    if (!curl) {
        std::cerr << "Failed to initialize CURL\n";
        return 1;
    }

    std::string response;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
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
    std::cout << "Raw response:\n" << response << "\n";

    return 0;
}
