#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace push_notifications_plugin {

// The link of a notification of Windows, `<scheme>:push-notification?<message>`, which the server writes into the `launch` of the toast. The message is a JSON object with `title`, `body` and `data` in percent encoding, so the tap opens the app with everything that the server sent.
class PushNotificationsLink final {
  public:
    using Json = nlohmann::json;

    // Returns the message of a link of the plugin, or nothing for any other link and for a message that is no JSON object.
    [[nodiscard]] static std::optional<Json> read(std::string_view link);

  private:
    static constexpr std::string_view kPath = "push-notification";

    [[nodiscard]] static std::optional<std::string> decode(std::string_view text);
};

} // namespace push_notifications_plugin
