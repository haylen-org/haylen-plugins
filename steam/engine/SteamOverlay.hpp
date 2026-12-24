#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamBridge.hpp"
#include "SteamClient.hpp"
#include "SteamReply.hpp"

namespace steam_plugin {

// The UI that Steam draws over the app: the overlay with its dialogs, pages and store, the rich presence that friends see in it, the invitations that the user accepts there and the floating keyboard, which reach the app as events of the plugin.
class SteamOverlay final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 6> kMethods{"openOverlay", "openOverlayPage", "openStore", "inviteToLobby", "setRichPresence", "clearRichPresence"};

    SteamOverlay(SteamClient& value, SteamBridge events, std::uint64_t group);

    void run(std::string_view method, const Json& params, const SteamReply& reply);

    // Tells whether the overlay shows, so the session asks for every frame while it does, since Steam draws the overlay into the frames that the app presents.
    [[nodiscard]] bool isOpen() const {
        return open;
    }

  private:
    void listen(std::uint64_t group);
    [[nodiscard]] static EOverlayToStoreFlag readStoreFlag(std::string_view name);

    SteamClient& client;
    SteamBridge bridge;
    bool open = false;
};

} // namespace steam_plugin
