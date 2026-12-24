#pragma once

#include <array>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamClient.hpp"
#include "SteamKeyboard.hpp"
#include "SteamReply.hpp"

namespace steam_plugin {

// The methods of the Lua API about the app on Steam: the state of Steam and its user, the downloadable content that the user owns and the places where Steam shows its own UI over the app.
class SteamApps final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 7> kMethods{"status", "ownsApp", "dlc", "installDlc", "uninstallDlc", "setNotificationPosition", "setFloatingKeyboard"};

    SteamApps(SteamClient& value, SteamKeyboard& input) : client(value), keyboard(input) {}

    void run(std::string_view method, const Json& params, const SteamReply& reply);

  private:
    [[nodiscard]] Json getStatus() const;
    [[nodiscard]] Json getDlc() const;
    [[nodiscard]] static ENotificationPosition readPosition(std::string_view name);

    SteamClient& client;
    SteamKeyboard& keyboard;
};

} // namespace steam_plugin
