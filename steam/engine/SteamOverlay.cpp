#include "SteamOverlay.hpp"

#include <string>

namespace steam_plugin {

SteamOverlay::SteamOverlay(SteamClient& value, SteamBridge events, std::uint64_t group) : client(value), bridge(events) {
    listen(group);
}

void SteamOverlay::run(std::string_view method, const Json& params, const SteamReply& reply) {
    ISteamFriends* friends = client.getInterfaces().friends;
    const bool opens = method == "openOverlay" || method == "openOverlayPage" || method == "openStore" || method == "inviteToLobby";
    if (opens && !client.getInterfaces().utils->IsOverlayEnabled()) {
        reply.reject("unsupported", "The overlay of Steam does not run over the app. Steam puts it over an app that starts from the Steam client, once the user allows it in the settings of Steam and a few seconds after the start.");
        return;
    }

    if (method == "openOverlay") {
        friends->ActivateGameOverlay(params.value("dialog", std::string("friends")).c_str());
    } else if (method == "openOverlayPage") {
        const EActivateGameOverlayToWebPageMode mode = params.value("modal", false) ? k_EActivateGameOverlayToWebPageMode_Modal : k_EActivateGameOverlayToWebPageMode_Default;
        friends->ActivateGameOverlayToWebPage(params.value("url", std::string()).c_str(), mode);
    } else if (method == "openStore") {
        const AppId_t app = params.value("appId", client.getAppId());
        friends->ActivateGameOverlayToStore(app, readStoreFlag(params.value("cart", std::string("none"))));
    } else if (method == "inviteToLobby") {
        friends->ActivateGameOverlayInviteDialog(CSteamID(std::stoull(params.value("lobby", std::string("0")))));
    } else if (method == "setRichPresence") {
        if (!friends->SetRichPresence(params.value("key", std::string()).c_str(), params.value("value", std::string()).c_str())) {
            reply.reject("invalid", "Steam refused the rich presence. A key holds at most 64 characters and a value at most 256, and a user holds at most 30 keys.");
            return;
        }
    } else if (method == "clearRichPresence") {
        friends->ClearRichPresence();
    }
    reply.resolve(true);
}

void SteamOverlay::listen(std::uint64_t group) {
    // clang-format off
    client.listen(group, GameOverlayActivated_t::k_iCallback, [this](const void* data) {
        const auto& activated = *static_cast<const GameOverlayActivated_t*>(data);
        open = activated.m_bActive != 0;
        bridge.emit("steam.overlayChanged", Json{{"active", open}, {"userInitiated", activated.m_bUserInitiated}}.dump());
    });
    client.listen(group, GameLobbyJoinRequested_t::k_iCallback, [this](const void* data) {
        const auto& requested = *static_cast<const GameLobbyJoinRequested_t*>(data);
        const Json payload{{"lobby", std::to_string(requested.m_steamIDLobby.ConvertToUint64())}, {"friend", std::to_string(requested.m_steamIDFriend.ConvertToUint64())}};
        bridge.emit("steam.lobbyJoinRequested", payload.dump());
    });
    client.listen(group, GameRichPresenceJoinRequested_t::k_iCallback, [this](const void* data) {
        const auto& requested = *static_cast<const GameRichPresenceJoinRequested_t*>(data);
        const Json payload{{"friend", std::to_string(requested.m_steamIDFriend.ConvertToUint64())}, {"connect", requested.m_rgchConnect}};
        bridge.emit("steam.richPresenceJoinRequested", payload.dump());
    });
    client.listen(group, FloatingGamepadTextInputDismissed_t::k_iCallback, [this](const void*) {
        bridge.emit("steam.keyboardDismissed", "{}");
    });
    client.listen(group, SteamShutdown_t::k_iCallback, [this](const void*) {
        bridge.emit("steam.shutdown", "{}");
    });
    // clang-format on
}

EOverlayToStoreFlag SteamOverlay::readStoreFlag(std::string_view name) {
    if (name == "add") {
        return k_EOverlayToStoreFlag_AddToCart;
    }
    if (name == "addAndShow") {
        return k_EOverlayToStoreFlag_AddToCartAndShow;
    }

    return k_EOverlayToStoreFlag_None;
}

} // namespace steam_plugin
