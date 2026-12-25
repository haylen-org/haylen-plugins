#include "PushNotificationsLink.hpp"

#include <charconv>
#include <cstddef>
#include <system_error>

namespace push_notifications_plugin {

// Windows may hand the app the link as it writes every address, with `//` after the scheme and `/` before the question mark.
std::optional<PushNotificationsLink::Json> PushNotificationsLink::read(std::string_view link) {
    const std::size_t scheme = link.find(':');
    const std::size_t question = link.find('?');
    if (scheme == std::string_view::npos || question == std::string_view::npos || scheme > question) {
        return std::nullopt;
    }

    std::string_view path = link.substr(scheme + 1, question - scheme - 1);
    if (path.starts_with("//")) {
        path.remove_prefix(2);
    }
    if (path.ends_with('/')) {
        path.remove_suffix(1);
    }
    if (path != kPath) {
        return std::nullopt;
    }

    const std::optional<std::string> text = decode(link.substr(question + 1));
    Json message = text ? Json::parse(*text, nullptr, false) : Json();
    if (!message.is_object()) {
        return std::nullopt;
    }
    return message;
}

std::optional<std::string> PushNotificationsLink::decode(std::string_view text) {
    static constexpr std::size_t kDigits = 2;
    std::string decoded;
    decoded.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '%') {
            decoded.push_back(text[index]);
            continue;
        }

        const std::string_view digits = text.substr(index + 1, kDigits);
        unsigned int byte = 0;
        const std::from_chars_result read = std::from_chars(digits.data(), digits.data() + digits.size(), byte, 16);
        if (digits.size() != kDigits || read.ec != std::errc() || read.ptr != digits.data() + digits.size()) {
            return std::nullopt;
        }
        decoded.push_back(static_cast<char>(byte));
        index += kDigits;
    }
    return decoded;
}

} // namespace push_notifications_plugin
