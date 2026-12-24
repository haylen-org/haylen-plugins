#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include <nlohmann/json.hpp>

#include "EosClient.hpp"
#include "EosReply.hpp"
#include "EpicOnlineServicesBridge.hpp"

namespace epic_online_services_plugin {

// The overlay of Epic Online Services and what the person does in it: it opens the list of friends, tells the app when the overlay shows, and hands the app the lobbies that the person joins from an invitation or the list of friends, and the achievements that the service unlocked.
class EosOverlay final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 1> kMethods{"showFriends"};

    EosOverlay(EosClient& value, EpicOnlineServicesBridge events, std::uint64_t owner);
    EosOverlay(const EosOverlay&) = delete;
    EosOverlay& operator=(const EosOverlay&) = delete;
    ~EosOverlay();

    void run(std::string_view method, const Json& params, const EosReply& reply);

    [[nodiscard]] bool isVisible() const {
        return visible;
    }

  private:
    void listen();
    void requestJoin(EOS_HLobbyDetails details);

    static void EOS_CALL onDisplay(const EOS_UI_OnDisplaySettingsUpdatedCallbackInfo* info);
    static void EOS_CALL onJoinAccepted(const EOS_Lobby_JoinLobbyAcceptedCallbackInfo* info);
    static void EOS_CALL onInviteAccepted(const EOS_Lobby_LobbyInviteAcceptedCallbackInfo* info);
    static void EOS_CALL onUnlocked(const EOS_Achievements_OnAchievementsUnlockedCallbackV2Info* info);

    EosClient& client;
    EpicOnlineServicesBridge bridge;
    std::uint64_t group = 0;
    bool visible = false;
    EOS_NotificationId displays = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId joins = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId invites = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId unlocks = EOS_INVALID_NOTIFICATIONID;
};

} // namespace epic_online_services_plugin
