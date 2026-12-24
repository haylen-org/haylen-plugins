#include "WebViewSettings.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace webview_plugin {

WebViewSettings::WebViewSettings(const nlohmann::json& params) {
    page = params.value("page", nlohmann::json{{"url", "about:blank"}});
    opensExternal = params.value("external", std::string("browser")) != "block";
    transparent = params.value("transparent", false);
    dataFolder = params.value("dataFolder", std::string());
    script = params.value("script", std::string());

    const auto list = params.find("allow");
    if (list == params.end() || !list->is_array()) {
        return;
    }
    std::vector<Origin> origins;
    for (const nlohmann::json& origin : *list) {
        Origin entry{.scheme = origin.value("scheme", std::string()), .host = origin.value("host", std::string()), .port = std::nullopt, .subdomains = origin.value("subdomains", false)};
        if (origin.contains("port") && origin["port"].is_number_integer()) {
            entry.port = origin["port"].get<int>();
        }
        origins.push_back(std::move(entry));
    }
    allow = std::move(origins);
}

bool WebViewSettings::allows(std::string_view url, std::string_view packageOrigin) const {
    const Address address = parse(url);
    if (address.scheme == "about" || address.scheme == "data" || address.scheme == "blob" || url.starts_with(packageOrigin)) {
        return true;
    }
    if (!allow) {
        return address.scheme == "http" || address.scheme == "https";
    }

    const std::optional<int> defaultPort = address.scheme == "https" ? std::optional(443) : address.scheme == "http" ? std::optional(80) : std::nullopt;
    const std::optional<int> port = address.port ? address.port : defaultPort;
    return std::ranges::any_of(*allow, [&](const Origin& origin) {
        const bool sameHost = address.host == origin.host || (origin.subdomains && address.host.ends_with("." + origin.host));
        return origin.scheme == address.scheme && sameHost && (!origin.port || origin.port == port);
    });
}

WebViewSettings::Address WebViewSettings::parse(std::string_view url) {
    Address address;
    const std::size_t colon = url.find(':');
    if (colon == std::string_view::npos) {
        return address;
    }
    address.scheme = std::string(url.substr(0, colon));
    std::ranges::transform(address.scheme, address.scheme.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    if (url.substr(colon, 3) != "://") {
        return address;
    }

    std::string_view authority = url.substr(colon + 3);
    authority = authority.substr(0, authority.find_first_of("/?#"));
    authority = authority.substr(authority.find('@') == std::string_view::npos ? 0 : authority.find('@') + 1);
    std::string_view host = authority;
    const std::size_t portAt = authority.starts_with('[') ? authority.find("]:") : authority.rfind(':');
    if (portAt != std::string_view::npos) {
        const std::size_t digits = authority.starts_with('[') ? portAt + 2 : portAt + 1;
        host = authority.substr(0, authority.starts_with('[') ? portAt + 1 : portAt);
        int port = 0;
        const std::string_view text = authority.substr(digits);
        if (std::from_chars(text.data(), text.data() + text.size(), port).ec == std::errc{}) {
            address.port = port;
        }
    }
    address.host = std::string(host);
    std::ranges::transform(address.host, address.host.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return address;
}

std::string WebViewSettings::literal(std::string_view text) {
    return nlohmann::json(std::string(text)).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

} // namespace webview_plugin
