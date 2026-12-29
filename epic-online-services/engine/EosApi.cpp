#include "EosApi.hpp"

#include <string_view>
#include <type_traits>

namespace epic_online_services_plugin {

std::string EosApi::load(const EosModule& module) {
    std::string missing;
    // clang-format off
    const auto bind = [&module, &missing](std::string_view name, auto& target) {
        using Pointer = std::remove_reference_t<decltype(target)>;
        target = reinterpret_cast<Pointer>(module.find(name));
        if (target == nullptr && missing.empty()) {
            missing = name;
        }
    };
    // clang-format on
    bind("EOS_Initialize", initialize);
    bind("EOS_Shutdown", shutdown);
    bind("EOS_EResult_ToString", resultToString);
    bind("EOS_EResult_IsOperationComplete", resultIsOperationComplete);
    bind("EOS_Logging_SetCallback", loggingSetCallback);
    bind("EOS_Logging_SetLogLevel", loggingSetLogLevel);
    bind("EOS_Platform_Create", platformCreate);
    bind("EOS_Platform_Release", platformRelease);
    bind("EOS_Platform_Tick", platformTick);
    bind("EOS_Platform_SetApplicationStatus", platformSetApplicationStatus);
    bind("EOS_Platform_SetNetworkStatus", platformSetNetworkStatus);
    bind("EOS_Platform_GetAuthInterface", platformGetAuthInterface);
    bind("EOS_Platform_GetConnectInterface", platformGetConnectInterface);
    bind("EOS_Platform_GetP2PInterface", platformGetP2pInterface);
    bind("EOS_Platform_GetLobbyInterface", platformGetLobbyInterface);
    bind("EOS_Platform_GetAchievementsInterface", platformGetAchievementsInterface);
    bind("EOS_Platform_GetStatsInterface", platformGetStatsInterface);
    bind("EOS_Platform_GetLeaderboardsInterface", platformGetLeaderboardsInterface);
    bind("EOS_Platform_GetUIInterface", platformGetUiInterface);
    bind("EOS_Platform_GetUserInfoInterface", platformGetUserInfoInterface);
    bind("EOS_ProductUserId_ToString", productUserIdToString);
    bind("EOS_ProductUserId_FromString", productUserIdFromString);
    bind("EOS_ProductUserId_IsValid", productUserIdIsValid);
    bind("EOS_EpicAccountId_ToString", epicAccountIdToString);
    bind("EOS_Auth_Login", authLogin);
    bind("EOS_Auth_Logout", authLogout);
    bind("EOS_Auth_CopyIdToken", authCopyIdToken);
    bind("EOS_Auth_IdToken_Release", authIdTokenRelease);
    bind("EOS_Auth_DeletePersistentAuth", authDeletePersistentAuth);
    bind("EOS_Connect_Login", connectLogin);
    bind("EOS_Connect_Logout", connectLogout);
    bind("EOS_Connect_CreateUser", connectCreateUser);
    bind("EOS_Connect_CreateDeviceId", connectCreateDeviceId);
    bind("EOS_Connect_CopyIdToken", connectCopyIdToken);
    bind("EOS_Connect_IdToken_Release", connectIdTokenRelease);
    bind("EOS_Connect_AddNotifyAuthExpiration", connectAddNotifyAuthExpiration);
    bind("EOS_Connect_RemoveNotifyAuthExpiration", connectRemoveNotifyAuthExpiration);
    bind("EOS_Connect_AddNotifyLoginStatusChanged", connectAddNotifyLoginStatusChanged);
    bind("EOS_Connect_RemoveNotifyLoginStatusChanged", connectRemoveNotifyLoginStatusChanged);
    bind("EOS_UserInfo_QueryUserInfo", userInfoQueryUserInfo);
    bind("EOS_UserInfo_CopyUserInfo", userInfoCopyUserInfo);
    bind("EOS_UserInfo_Release", userInfoRelease);
    bind("EOS_P2P_SendPacket", p2pSendPacket);
    bind("EOS_P2P_GetNextReceivedPacketSize", p2pGetNextReceivedPacketSize);
    bind("EOS_P2P_ReceivePacket", p2pReceivePacket);
    bind("EOS_P2P_AcceptConnection", p2pAcceptConnection);
    bind("EOS_P2P_CloseConnection", p2pCloseConnection);
    bind("EOS_P2P_CloseConnections", p2pCloseConnections);
    bind("EOS_P2P_AddNotifyPeerConnectionClosed", p2pAddNotifyPeerConnectionClosed);
    bind("EOS_P2P_RemoveNotifyPeerConnectionClosed", p2pRemoveNotifyPeerConnectionClosed);
    bind("EOS_Lobby_CreateLobby", lobbyCreateLobby);
    bind("EOS_Lobby_JoinLobbyById", lobbyJoinLobbyById);
    bind("EOS_Lobby_LeaveLobby", lobbyLeaveLobby);
    bind("EOS_Lobby_KickMember", lobbyKickMember);
    bind("EOS_Lobby_PromoteMember", lobbyPromoteMember);
    bind("EOS_Lobby_UpdateLobbyModification", lobbyUpdateLobbyModification);
    bind("EOS_Lobby_UpdateLobby", lobbyUpdateLobby);
    bind("EOS_Lobby_CopyLobbyDetailsHandle", lobbyCopyLobbyDetailsHandle);
    bind("EOS_Lobby_CopyLobbyDetailsHandleByUiEventId", lobbyCopyLobbyDetailsHandleByUiEventId);
    bind("EOS_Lobby_CreateLobbySearch", lobbyCreateLobbySearch);
    bind("EOS_Lobby_AddNotifyLobbyUpdateReceived", lobbyAddNotifyLobbyUpdateReceived);
    bind("EOS_Lobby_RemoveNotifyLobbyUpdateReceived", lobbyRemoveNotifyLobbyUpdateReceived);
    bind("EOS_Lobby_AddNotifyLobbyMemberUpdateReceived", lobbyAddNotifyLobbyMemberUpdateReceived);
    bind("EOS_Lobby_RemoveNotifyLobbyMemberUpdateReceived", lobbyRemoveNotifyLobbyMemberUpdateReceived);
    bind("EOS_Lobby_AddNotifyLobbyMemberStatusReceived", lobbyAddNotifyLobbyMemberStatusReceived);
    bind("EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived", lobbyRemoveNotifyLobbyMemberStatusReceived);
    bind("EOS_Lobby_AddNotifyLobbyInviteAccepted", lobbyAddNotifyLobbyInviteAccepted);
    bind("EOS_Lobby_RemoveNotifyLobbyInviteAccepted", lobbyRemoveNotifyLobbyInviteAccepted);
    bind("EOS_Lobby_AddNotifyJoinLobbyAccepted", lobbyAddNotifyJoinLobbyAccepted);
    bind("EOS_Lobby_RemoveNotifyJoinLobbyAccepted", lobbyRemoveNotifyJoinLobbyAccepted);
    bind("EOS_Lobby_Attribute_Release", lobbyAttributeRelease);
    bind("EOS_LobbyModification_AddAttribute", lobbyModificationAddAttribute);
    bind("EOS_LobbyModification_RemoveAttribute", lobbyModificationRemoveAttribute);
    bind("EOS_LobbyModification_AddMemberAttribute", lobbyModificationAddMemberAttribute);
    bind("EOS_LobbyModification_RemoveMemberAttribute", lobbyModificationRemoveMemberAttribute);
    bind("EOS_LobbyModification_SetPermissionLevel", lobbyModificationSetPermissionLevel);
    bind("EOS_LobbyModification_Release", lobbyModificationRelease);
    bind("EOS_LobbySearch_SetLobbyId", lobbySearchSetLobbyId);
    bind("EOS_LobbySearch_SetParameter", lobbySearchSetParameter);
    bind("EOS_LobbySearch_Find", lobbySearchFind);
    bind("EOS_LobbySearch_GetSearchResultCount", lobbySearchGetSearchResultCount);
    bind("EOS_LobbySearch_CopySearchResultByIndex", lobbySearchCopySearchResultByIndex);
    bind("EOS_LobbySearch_Release", lobbySearchRelease);
    bind("EOS_LobbyDetails_GetLobbyOwner", lobbyDetailsGetLobbyOwner);
    bind("EOS_LobbyDetails_CopyInfo", lobbyDetailsCopyInfo);
    bind("EOS_LobbyDetails_Info_Release", lobbyDetailsInfoRelease);
    bind("EOS_LobbyDetails_GetMemberCount", lobbyDetailsGetMemberCount);
    bind("EOS_LobbyDetails_GetMemberByIndex", lobbyDetailsGetMemberByIndex);
    bind("EOS_LobbyDetails_GetAttributeCount", lobbyDetailsGetAttributeCount);
    bind("EOS_LobbyDetails_CopyAttributeByIndex", lobbyDetailsCopyAttributeByIndex);
    bind("EOS_LobbyDetails_CopyAttributeByKey", lobbyDetailsCopyAttributeByKey);
    bind("EOS_LobbyDetails_GetMemberAttributeCount", lobbyDetailsGetMemberAttributeCount);
    bind("EOS_LobbyDetails_CopyMemberAttributeByIndex", lobbyDetailsCopyMemberAttributeByIndex);
    bind("EOS_LobbyDetails_CopyMemberAttributeByKey", lobbyDetailsCopyMemberAttributeByKey);
    bind("EOS_LobbyDetails_Release", lobbyDetailsRelease);
    bind("EOS_Achievements_QueryDefinitions", achievementsQueryDefinitions);
    bind("EOS_Achievements_GetAchievementDefinitionCount", achievementsGetAchievementDefinitionCount);
    bind("EOS_Achievements_CopyAchievementDefinitionV2ByIndex", achievementsCopyAchievementDefinitionV2ByIndex);
    bind("EOS_Achievements_DefinitionV2_Release", achievementsDefinitionV2Release);
    bind("EOS_Achievements_QueryPlayerAchievements", achievementsQueryPlayerAchievements);
    bind("EOS_Achievements_GetPlayerAchievementCount", achievementsGetPlayerAchievementCount);
    bind("EOS_Achievements_CopyPlayerAchievementByIndex", achievementsCopyPlayerAchievementByIndex);
    bind("EOS_Achievements_PlayerAchievement_Release", achievementsPlayerAchievementRelease);
    bind("EOS_Achievements_UnlockAchievements", achievementsUnlockAchievements);
    bind("EOS_Achievements_AddNotifyAchievementsUnlockedV2", achievementsAddNotifyAchievementsUnlockedV2);
    bind("EOS_Achievements_RemoveNotifyAchievementsUnlocked", achievementsRemoveNotifyAchievementsUnlocked);
    bind("EOS_Stats_IngestStat", statsIngestStat);
    bind("EOS_Stats_QueryStats", statsQueryStats);
    bind("EOS_Stats_CopyStatByName", statsCopyStatByName);
    bind("EOS_Stats_Stat_Release", statsStatRelease);
    bind("EOS_Leaderboards_QueryLeaderboardRanks", leaderboardsQueryLeaderboardRanks);
    bind("EOS_Leaderboards_GetLeaderboardRecordCount", leaderboardsGetLeaderboardRecordCount);
    bind("EOS_Leaderboards_CopyLeaderboardRecordByIndex", leaderboardsCopyLeaderboardRecordByIndex);
    bind("EOS_Leaderboards_LeaderboardRecord_Release", leaderboardsLeaderboardRecordRelease);
    bind("EOS_UI_ShowFriends", uiShowFriends);
    bind("EOS_UI_AcknowledgeEventId", uiAcknowledgeEventId);
    bind("EOS_UI_AddNotifyDisplaySettingsUpdated", uiAddNotifyDisplaySettingsUpdated);
    bind("EOS_UI_RemoveNotifyDisplaySettingsUpdated", uiRemoveNotifyDisplaySettingsUpdated);
    return missing;
}

} // namespace epic_online_services_plugin
