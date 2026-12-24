#include "EosOverlay.hpp"

#include <string>

namespace epic_online_services_plugin {

EosOverlay::EosOverlay(EosClient& value, EpicOnlineServicesBridge events, std::uint64_t owner) : client(value), bridge(events), group(owner) {
    if (client.isRunning()) {
        listen();
    }
}

// The SDK removes a notification at once, so no callback reaches the overlay after this.
EosOverlay::~EosOverlay() {
    if (!client.isRunning()) {
        return;
    }

    const EosApi& api = client.getApi();
    const EosClient::Interfaces& interfaces = client.getInterfaces();
    api.uiRemoveNotifyDisplaySettingsUpdated(interfaces.ui, displays);
    api.lobbyRemoveNotifyJoinLobbyAccepted(interfaces.lobby, joins);
    api.lobbyRemoveNotifyLobbyInviteAccepted(interfaces.lobby, invites);
    api.achievementsRemoveNotifyAchievementsUnlocked(interfaces.achievements, unlocks);
}

// The list of friends belongs to the Epic account, so it opens only after a sign-in with one.
void EosOverlay::run(std::string_view method, const Json&, const EosReply& reply) {
    if (method != "showFriends") {
        return;
    }

    if (client.getUser().epic == nullptr) {
        reply.reject("denied", "The friends of Epic Online Services belong to an Epic account. Sign in with \"accountPortal\", \"persistent\", \"exchangeCode\" or \"developer\" first.");
        return;
    }

    EOS_UI_ShowFriendsOptions options{};
    options.ApiVersion = EOS_UI_SHOWFRIENDS_API_LATEST;
    options.LocalUserId = client.getUser().epic;
    // clang-format off
    void* pending = client.await<EOS_UI_ShowFriendsCallbackInfo>(group, [this, reply](const void* data) {
        const auto& shown = *static_cast<const EOS_UI_ShowFriendsCallbackInfo*>(data);
        if (shown.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "The overlay of Epic Online Services did not open: " + client.describe(shown.ResultCode) + ".");
            return;
        }

        reply.resolve(true);
    });
    // clang-format on
    client.getApi().uiShowFriends(client.getInterfaces().ui, &options, pending, &EosClient::complete<EOS_UI_ShowFriendsCallbackInfo>);
}

void EosOverlay::listen() {
    const EosApi& api = client.getApi();
    const EosClient::Interfaces& interfaces = client.getInterfaces();
    EOS_UI_AddNotifyDisplaySettingsUpdatedOptions displayOptions{};
    displayOptions.ApiVersion = EOS_UI_ADDNOTIFYDISPLAYSETTINGSUPDATED_API_LATEST;
    displays = api.uiAddNotifyDisplaySettingsUpdated(interfaces.ui, &displayOptions, this, &EosOverlay::onDisplay);
    EOS_Lobby_AddNotifyJoinLobbyAcceptedOptions joinOptions{};
    joinOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYJOINLOBBYACCEPTED_API_LATEST;
    joins = api.lobbyAddNotifyJoinLobbyAccepted(interfaces.lobby, &joinOptions, this, &EosOverlay::onJoinAccepted);
    EOS_Lobby_AddNotifyLobbyInviteAcceptedOptions inviteOptions{};
    inviteOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYINVITEACCEPTED_API_LATEST;
    invites = api.lobbyAddNotifyLobbyInviteAccepted(interfaces.lobby, &inviteOptions, this, &EosOverlay::onInviteAccepted);
    EOS_Achievements_AddNotifyAchievementsUnlockedV2Options unlockOptions{};
    unlockOptions.ApiVersion = EOS_ACHIEVEMENTS_ADDNOTIFYACHIEVEMENTSUNLOCKEDV2_API_LATEST;
    unlocks = api.achievementsAddNotifyAchievementsUnlockedV2(interfaces.achievements, &unlockOptions, this, &EosOverlay::onUnlocked);
}

void EosOverlay::requestJoin(EOS_HLobbyDetails details) {
    EOS_LobbyDetails_CopyInfoOptions options{};
    options.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* info = nullptr;
    if (client.getApi().lobbyDetailsCopyInfo(details, &options, &info) == EOS_EResult::EOS_Success && info != nullptr) {
        bridge.emit("epic-online-services.lobbyJoinRequested", Json{{"lobby", info->LobbyId}}.dump(), EpicOnlineServicesBridge::Delivery::Retained);
        client.getApi().lobbyDetailsInfoRelease(info);
    }
    client.getApi().lobbyDetailsRelease(details);
}

void EOS_CALL EosOverlay::onDisplay(const EOS_UI_OnDisplaySettingsUpdatedCallbackInfo* info) {
    auto* overlay = static_cast<EosOverlay*>(info->ClientData);
    // clang-format off
    overlay->client.protect("The overlay", [&]() {
        overlay->visible = info->bIsVisible == EOS_TRUE;
        overlay->bridge.emit("epic-online-services.overlayChanged", Json{{"visible", overlay->visible}, {"exclusiveInput", info->bIsExclusiveInput == EOS_TRUE}}.dump());
    });
    // clang-format on
}

// A join from the list of friends names an event of the overlay, which the plugin answers once it found the lobby.
void EOS_CALL EosOverlay::onJoinAccepted(const EOS_Lobby_JoinLobbyAcceptedCallbackInfo* info) {
    auto* overlay = static_cast<EosOverlay*>(info->ClientData);
    // clang-format off
    overlay->client.protect("A join from the overlay", [&]() {
        const EosApi& api = overlay->client.getApi();
        EOS_Lobby_CopyLobbyDetailsHandleByUiEventIdOptions options{};
        options.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYUIEVENTID_API_LATEST;
        options.UiEventId = info->UiEventId;
        EOS_HLobbyDetails details = nullptr;
        const EOS_EResult copied = api.lobbyCopyLobbyDetailsHandleByUiEventId(overlay->client.getInterfaces().lobby, &options, &details);
        if (copied == EOS_EResult::EOS_Success && details != nullptr) {
            overlay->requestJoin(details);
        }

        EOS_UI_AcknowledgeEventIdOptions acknowledge{};
        acknowledge.ApiVersion = EOS_UI_ACKNOWLEDGEEVENTID_API_LATEST;
        acknowledge.UiEventId = info->UiEventId;
        acknowledge.Result = copied;
        api.uiAcknowledgeEventId(overlay->client.getInterfaces().ui, &acknowledge);
    });
    // clang-format on
}

void EOS_CALL EosOverlay::onInviteAccepted(const EOS_Lobby_LobbyInviteAcceptedCallbackInfo* info) {
    auto* overlay = static_cast<EosOverlay*>(info->ClientData);
    // clang-format off
    overlay->client.protect("An accepted invitation", [&]() {
        if (info->LobbyId != nullptr) {
            overlay->bridge.emit("epic-online-services.lobbyJoinRequested", Json{{"lobby", info->LobbyId}}.dump(), EpicOnlineServicesBridge::Delivery::Retained);
        }
    });
    // clang-format on
}

void EOS_CALL EosOverlay::onUnlocked(const EOS_Achievements_OnAchievementsUnlockedCallbackV2Info* info) {
    auto* overlay = static_cast<EosOverlay*>(info->ClientData);
    // clang-format off
    overlay->client.protect("An unlocked achievement", [&]() {
        overlay->bridge.emit("epic-online-services.achievementUnlocked", Json{{"id", info->AchievementId != nullptr ? info->AchievementId : ""}, {"time", info->UnlockTime}}.dump());
    });
    // clang-format on
}

} // namespace epic_online_services_plugin
