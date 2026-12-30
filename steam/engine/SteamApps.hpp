#pragma once

#include <array>
#include <cstddef>
#include <span>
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
    // The names of `ESteamHardwareType` and of `ESteamHardwareDefaultConfig` in the order of their values.
    static constexpr std::array<std::string_view, 4> kHardware{"none", "steamDeck", "steamMachine", "steamFrame"};
    static constexpr std::array<std::string_view, 8> kDefaultSettings{"none", "low", "medium", "high", "max", "steamDeck", "steamMachine", "steamFrame"};
    // What a newer Steam client answers that the SDK of the build does not know.
    static constexpr std::string_view kOther = "other";

    [[nodiscard]] Json getStatus() const;
    [[nodiscard]] Json getDlc() const;
    [[nodiscard]] static std::string_view getName(std::span<const std::string_view> names, std::size_t value) {
        return value < names.size() ? names[value] : kOther;
    }
    [[nodiscard]] static ENotificationPosition readPosition(std::string_view name);

    SteamClient& client;
    SteamKeyboard& keyboard;
};

} // namespace steam_plugin
