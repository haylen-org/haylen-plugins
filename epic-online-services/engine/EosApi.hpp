#pragma once

#include <string>

#include <eos_achievements.h>
#include <eos_auth.h>
#include <eos_connect.h>
#include <eos_leaderboards.h>
#include <eos_lobby.h>
#include <eos_logging.h>
#include <eos_p2p.h>
#include <eos_sdk.h>
#include <eos_stats.h>
#include <eos_ui.h>
#include <eos_userinfo.h>

#include "EosModule.hpp"

namespace epic_online_services_plugin {

// The functions of the SDK of Epic Online Services that the plugin calls, which it finds in the library at run time by the names of the C API, so the engine part links no library of the SDK.
struct EosApi {
    decltype(&::EOS_Initialize) initialize = nullptr;
    decltype(&::EOS_Shutdown) shutdown = nullptr;
    decltype(&::EOS_EResult_ToString) resultToString = nullptr;
    decltype(&::EOS_EResult_IsOperationComplete) resultIsOperationComplete = nullptr;
    decltype(&::EOS_Logging_SetCallback) loggingSetCallback = nullptr;
    decltype(&::EOS_Logging_SetLogLevel) loggingSetLogLevel = nullptr;
    decltype(&::EOS_Platform_Create) platformCreate = nullptr;
    decltype(&::EOS_Platform_Release) platformRelease = nullptr;
    decltype(&::EOS_Platform_Tick) platformTick = nullptr;
    decltype(&::EOS_Platform_SetApplicationStatus) platformSetApplicationStatus = nullptr;
    decltype(&::EOS_Platform_SetNetworkStatus) platformSetNetworkStatus = nullptr;
    decltype(&::EOS_Platform_GetAuthInterface) platformGetAuthInterface = nullptr;
    decltype(&::EOS_Platform_GetConnectInterface) platformGetConnectInterface = nullptr;
    decltype(&::EOS_Platform_GetP2PInterface) platformGetP2pInterface = nullptr;
    decltype(&::EOS_Platform_GetLobbyInterface) platformGetLobbyInterface = nullptr;
    decltype(&::EOS_Platform_GetAchievementsInterface) platformGetAchievementsInterface = nullptr;
    decltype(&::EOS_Platform_GetStatsInterface) platformGetStatsInterface = nullptr;
    decltype(&::EOS_Platform_GetLeaderboardsInterface) platformGetLeaderboardsInterface = nullptr;
    decltype(&::EOS_Platform_GetUIInterface) platformGetUiInterface = nullptr;
    decltype(&::EOS_Platform_GetUserInfoInterface) platformGetUserInfoInterface = nullptr;
    decltype(&::EOS_ProductUserId_ToString) productUserIdToString = nullptr;
    decltype(&::EOS_ProductUserId_FromString) productUserIdFromString = nullptr;
    decltype(&::EOS_ProductUserId_IsValid) productUserIdIsValid = nullptr;
    decltype(&::EOS_EpicAccountId_ToString) epicAccountIdToString = nullptr;
    decltype(&::EOS_Auth_Login) authLogin = nullptr;
    decltype(&::EOS_Auth_Logout) authLogout = nullptr;
    decltype(&::EOS_Auth_CopyIdToken) authCopyIdToken = nullptr;
    decltype(&::EOS_Auth_IdToken_Release) authIdTokenRelease = nullptr;
    decltype(&::EOS_Auth_DeletePersistentAuth) authDeletePersistentAuth = nullptr;
    decltype(&::EOS_Connect_Login) connectLogin = nullptr;
    decltype(&::EOS_Connect_Logout) connectLogout = nullptr;
    decltype(&::EOS_Connect_CreateUser) connectCreateUser = nullptr;
    decltype(&::EOS_Connect_CreateDeviceId) connectCreateDeviceId = nullptr;
    decltype(&::EOS_Connect_CopyIdToken) connectCopyIdToken = nullptr;
    decltype(&::EOS_Connect_IdToken_Release) connectIdTokenRelease = nullptr;
    decltype(&::EOS_Connect_AddNotifyAuthExpiration) connectAddNotifyAuthExpiration = nullptr;
    decltype(&::EOS_Connect_RemoveNotifyAuthExpiration) connectRemoveNotifyAuthExpiration = nullptr;
    decltype(&::EOS_Connect_AddNotifyLoginStatusChanged) connectAddNotifyLoginStatusChanged = nullptr;
    decltype(&::EOS_Connect_RemoveNotifyLoginStatusChanged) connectRemoveNotifyLoginStatusChanged = nullptr;
    decltype(&::EOS_UserInfo_QueryUserInfo) userInfoQueryUserInfo = nullptr;
    decltype(&::EOS_UserInfo_CopyUserInfo) userInfoCopyUserInfo = nullptr;
    decltype(&::EOS_UserInfo_Release) userInfoRelease = nullptr;
    decltype(&::EOS_P2P_SendPacket) p2pSendPacket = nullptr;
    decltype(&::EOS_P2P_GetNextReceivedPacketSize) p2pGetNextReceivedPacketSize = nullptr;
    decltype(&::EOS_P2P_ReceivePacket) p2pReceivePacket = nullptr;
    decltype(&::EOS_P2P_AcceptConnection) p2pAcceptConnection = nullptr;
    decltype(&::EOS_P2P_CloseConnection) p2pCloseConnection = nullptr;
    decltype(&::EOS_P2P_CloseConnections) p2pCloseConnections = nullptr;
    decltype(&::EOS_P2P_AddNotifyPeerConnectionClosed) p2pAddNotifyPeerConnectionClosed = nullptr;
    decltype(&::EOS_P2P_RemoveNotifyPeerConnectionClosed) p2pRemoveNotifyPeerConnectionClosed = nullptr;
    decltype(&::EOS_Lobby_CreateLobby) lobbyCreateLobby = nullptr;
    decltype(&::EOS_Lobby_JoinLobbyById) lobbyJoinLobbyById = nullptr;
    decltype(&::EOS_Lobby_LeaveLobby) lobbyLeaveLobby = nullptr;
    decltype(&::EOS_Lobby_KickMember) lobbyKickMember = nullptr;
    decltype(&::EOS_Lobby_PromoteMember) lobbyPromoteMember = nullptr;
    decltype(&::EOS_Lobby_UpdateLobbyModification) lobbyUpdateLobbyModification = nullptr;
    decltype(&::EOS_Lobby_UpdateLobby) lobbyUpdateLobby = nullptr;
    decltype(&::EOS_Lobby_CopyLobbyDetailsHandle) lobbyCopyLobbyDetailsHandle = nullptr;
    decltype(&::EOS_Lobby_CopyLobbyDetailsHandleByUiEventId) lobbyCopyLobbyDetailsHandleByUiEventId = nullptr;
    decltype(&::EOS_Lobby_CreateLobbySearch) lobbyCreateLobbySearch = nullptr;
    decltype(&::EOS_Lobby_AddNotifyLobbyUpdateReceived) lobbyAddNotifyLobbyUpdateReceived = nullptr;
    decltype(&::EOS_Lobby_RemoveNotifyLobbyUpdateReceived) lobbyRemoveNotifyLobbyUpdateReceived = nullptr;
    decltype(&::EOS_Lobby_AddNotifyLobbyMemberUpdateReceived) lobbyAddNotifyLobbyMemberUpdateReceived = nullptr;
    decltype(&::EOS_Lobby_RemoveNotifyLobbyMemberUpdateReceived) lobbyRemoveNotifyLobbyMemberUpdateReceived = nullptr;
    decltype(&::EOS_Lobby_AddNotifyLobbyMemberStatusReceived) lobbyAddNotifyLobbyMemberStatusReceived = nullptr;
    decltype(&::EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived) lobbyRemoveNotifyLobbyMemberStatusReceived = nullptr;
    decltype(&::EOS_Lobby_AddNotifyLobbyInviteAccepted) lobbyAddNotifyLobbyInviteAccepted = nullptr;
    decltype(&::EOS_Lobby_RemoveNotifyLobbyInviteAccepted) lobbyRemoveNotifyLobbyInviteAccepted = nullptr;
    decltype(&::EOS_Lobby_AddNotifyJoinLobbyAccepted) lobbyAddNotifyJoinLobbyAccepted = nullptr;
    decltype(&::EOS_Lobby_RemoveNotifyJoinLobbyAccepted) lobbyRemoveNotifyJoinLobbyAccepted = nullptr;
    decltype(&::EOS_Lobby_Attribute_Release) lobbyAttributeRelease = nullptr;
    decltype(&::EOS_LobbyModification_AddAttribute) lobbyModificationAddAttribute = nullptr;
    decltype(&::EOS_LobbyModification_RemoveAttribute) lobbyModificationRemoveAttribute = nullptr;
    decltype(&::EOS_LobbyModification_AddMemberAttribute) lobbyModificationAddMemberAttribute = nullptr;
    decltype(&::EOS_LobbyModification_RemoveMemberAttribute) lobbyModificationRemoveMemberAttribute = nullptr;
    decltype(&::EOS_LobbyModification_SetPermissionLevel) lobbyModificationSetPermissionLevel = nullptr;
    decltype(&::EOS_LobbyModification_Release) lobbyModificationRelease = nullptr;
    decltype(&::EOS_LobbySearch_SetLobbyId) lobbySearchSetLobbyId = nullptr;
    decltype(&::EOS_LobbySearch_SetParameter) lobbySearchSetParameter = nullptr;
    decltype(&::EOS_LobbySearch_Find) lobbySearchFind = nullptr;
    decltype(&::EOS_LobbySearch_GetSearchResultCount) lobbySearchGetSearchResultCount = nullptr;
    decltype(&::EOS_LobbySearch_CopySearchResultByIndex) lobbySearchCopySearchResultByIndex = nullptr;
    decltype(&::EOS_LobbySearch_Release) lobbySearchRelease = nullptr;
    decltype(&::EOS_LobbyDetails_GetLobbyOwner) lobbyDetailsGetLobbyOwner = nullptr;
    decltype(&::EOS_LobbyDetails_CopyInfo) lobbyDetailsCopyInfo = nullptr;
    decltype(&::EOS_LobbyDetails_Info_Release) lobbyDetailsInfoRelease = nullptr;
    decltype(&::EOS_LobbyDetails_GetMemberCount) lobbyDetailsGetMemberCount = nullptr;
    decltype(&::EOS_LobbyDetails_GetMemberByIndex) lobbyDetailsGetMemberByIndex = nullptr;
    decltype(&::EOS_LobbyDetails_GetAttributeCount) lobbyDetailsGetAttributeCount = nullptr;
    decltype(&::EOS_LobbyDetails_CopyAttributeByIndex) lobbyDetailsCopyAttributeByIndex = nullptr;
    decltype(&::EOS_LobbyDetails_CopyAttributeByKey) lobbyDetailsCopyAttributeByKey = nullptr;
    decltype(&::EOS_LobbyDetails_GetMemberAttributeCount) lobbyDetailsGetMemberAttributeCount = nullptr;
    decltype(&::EOS_LobbyDetails_CopyMemberAttributeByIndex) lobbyDetailsCopyMemberAttributeByIndex = nullptr;
    decltype(&::EOS_LobbyDetails_CopyMemberAttributeByKey) lobbyDetailsCopyMemberAttributeByKey = nullptr;
    decltype(&::EOS_LobbyDetails_Release) lobbyDetailsRelease = nullptr;
    decltype(&::EOS_Achievements_QueryDefinitions) achievementsQueryDefinitions = nullptr;
    decltype(&::EOS_Achievements_GetAchievementDefinitionCount) achievementsGetAchievementDefinitionCount = nullptr;
    decltype(&::EOS_Achievements_CopyAchievementDefinitionV2ByIndex) achievementsCopyAchievementDefinitionV2ByIndex = nullptr;
    decltype(&::EOS_Achievements_DefinitionV2_Release) achievementsDefinitionV2Release = nullptr;
    decltype(&::EOS_Achievements_QueryPlayerAchievements) achievementsQueryPlayerAchievements = nullptr;
    decltype(&::EOS_Achievements_GetPlayerAchievementCount) achievementsGetPlayerAchievementCount = nullptr;
    decltype(&::EOS_Achievements_CopyPlayerAchievementByIndex) achievementsCopyPlayerAchievementByIndex = nullptr;
    decltype(&::EOS_Achievements_PlayerAchievement_Release) achievementsPlayerAchievementRelease = nullptr;
    decltype(&::EOS_Achievements_UnlockAchievements) achievementsUnlockAchievements = nullptr;
    decltype(&::EOS_Achievements_AddNotifyAchievementsUnlockedV2) achievementsAddNotifyAchievementsUnlockedV2 = nullptr;
    decltype(&::EOS_Achievements_RemoveNotifyAchievementsUnlocked) achievementsRemoveNotifyAchievementsUnlocked = nullptr;
    decltype(&::EOS_Stats_IngestStat) statsIngestStat = nullptr;
    decltype(&::EOS_Stats_QueryStats) statsQueryStats = nullptr;
    decltype(&::EOS_Stats_CopyStatByName) statsCopyStatByName = nullptr;
    decltype(&::EOS_Stats_Stat_Release) statsStatRelease = nullptr;
    decltype(&::EOS_Leaderboards_QueryLeaderboardRanks) leaderboardsQueryLeaderboardRanks = nullptr;
    decltype(&::EOS_Leaderboards_GetLeaderboardRecordCount) leaderboardsGetLeaderboardRecordCount = nullptr;
    decltype(&::EOS_Leaderboards_CopyLeaderboardRecordByIndex) leaderboardsCopyLeaderboardRecordByIndex = nullptr;
    decltype(&::EOS_Leaderboards_LeaderboardRecord_Release) leaderboardsLeaderboardRecordRelease = nullptr;
    decltype(&::EOS_UI_ShowFriends) uiShowFriends = nullptr;
    decltype(&::EOS_UI_AcknowledgeEventId) uiAcknowledgeEventId = nullptr;
    decltype(&::EOS_UI_AddNotifyDisplaySettingsUpdated) uiAddNotifyDisplaySettingsUpdated = nullptr;
    decltype(&::EOS_UI_RemoveNotifyDisplaySettingsUpdated) uiRemoveNotifyDisplaySettingsUpdated = nullptr;

    // Finds every function in the library and answers the name of the first one it lacks, or an empty text.
    [[nodiscard]] std::string load(const EosModule& module);
};

} // namespace epic_online_services_plugin
