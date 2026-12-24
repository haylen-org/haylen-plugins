#include "SteamStats.hpp"

#include <algorithm>
#include <vector>

namespace steam_plugin {

void SteamStats::run(std::string_view method, const Json& params, const SteamReply& reply) {
    ISteamUserStats* stats = client.getInterfaces().stats;
    const std::string name = params.value("name", std::string());
    if (method == "achievements") {
        reply.resolve(getAchievements());
    } else if (method == "unlockAchievement" || method == "clearAchievement") {
        const bool changed = method == "unlockAchievement" ? stats->SetAchievement(name.c_str()) : stats->ClearAchievement(name.c_str());
        if (!changed) {
            reply.reject("notFound", "Steam has no achievement \"" + name + "\" for the app. Add it on the page of the achievements of the app in Steamworks.");
            return;
        }
        reply.resolve(stats->StoreStats());
    } else if (method == "achievementProgress") {
        reply.resolve(stats->IndicateAchievementProgress(name.c_str(), params.value("current", 0U), params.value("max", 0U)));
    } else if (method == "stat") {
        getStat(name, params, reply);
    } else if (method == "setStat") {
        setStat(name, params, reply);
    } else if (method == "storeStats") {
        reply.resolve(stats->StoreStats());
    } else if (method == "resetStats") {
        reply.resolve(stats->ResetAllStats(params.value("achievements", false)));
    } else if (method == "findLeaderboard") {
        findLeaderboard(name, params, reply);
    } else if (method == "uploadScore") {
        uploadScore(readBoard(params), params, reply);
    } else if (method == "leaderboardEntries") {
        getEntries(readBoard(params), params, reply);
    }
}

SteamStats::Json SteamStats::getAchievements() const {
    ISteamUserStats* stats = client.getInterfaces().stats;
    Json list = Json::array();
    const std::uint32_t count = stats->GetNumAchievements();
    for (std::uint32_t index = 0; index < count; ++index) {
        const char* name = stats->GetAchievementName(index);
        bool unlocked = false;
        std::uint32_t time = 0;
        stats->GetAchievementAndUnlockTime(name, &unlocked, &time);
        list.push_back({
            {"name", name},
            {"title", stats->GetAchievementDisplayAttribute(name, "name")},
            {"description", stats->GetAchievementDisplayAttribute(name, "desc")},
            {"hidden", std::string_view(stats->GetAchievementDisplayAttribute(name, "hidden")) == "1"},
            {"unlocked", unlocked},
            {"unlockTime", time},
        });
    }

    return list;
}

// A stat of Steam is an integer or a float by its definition in Steamworks, which the call names in `kind`.
void SteamStats::getStat(const std::string& name, const Json& params, const SteamReply& reply) const {
    ISteamUserStats* stats = client.getInterfaces().stats;
    bool found = false;
    Json value;
    if (params.value("kind", std::string("integer")) == "float") {
        float number = 0;
        found = stats->GetStat(name.c_str(), &number);
        value = number;
    } else {
        std::int32_t number = 0;
        found = stats->GetStat(name.c_str(), &number);
        value = number;
    }

    if (!found) {
        reply.reject("notFound", "Steam has no stat \"" + name + "\" of that kind for the app. Add it on the page of the stats of the app in Steamworks, or name its kind.");
        return;
    }
    reply.resolve(value);
}

void SteamStats::setStat(const std::string& name, const Json& params, const SteamReply& reply) const {
    ISteamUserStats* stats = client.getInterfaces().stats;
    const bool isFloat = params.value("kind", std::string("integer")) == "float";
    const bool set = isFloat ? stats->SetStat(name.c_str(), params.value("value", 0.0F)) : stats->SetStat(name.c_str(), params.value("value", std::int32_t{0}));
    if (!set) {
        reply.reject("notFound", "Steam has no stat \"" + name + "\" of that kind for the app, or the value breaks its limits. Check the stat in Steamworks.");
        return;
    }
    reply.resolve(params.value("store", true) ? stats->StoreStats() : true);
}

void SteamStats::findLeaderboard(const std::string& name, const Json& params, const SteamReply& reply) {
    ISteamUserStats* stats = client.getInterfaces().stats;
    SteamAPICall_t call = k_uAPICallInvalid;
    if (params.value("create", false)) {
        const ELeaderboardSortMethod sort = params.value("sort", std::string("descending")) == "ascending" ? k_ELeaderboardSortMethodAscending : k_ELeaderboardSortMethodDescending;
        const std::string display = params.value("display", std::string("numeric"));
        const ELeaderboardDisplayType type = display == "seconds" ? k_ELeaderboardDisplayTypeTimeSeconds : display == "milliseconds" ? k_ELeaderboardDisplayTypeTimeMilliSeconds : k_ELeaderboardDisplayTypeNumeric;
        call = stats->FindOrCreateLeaderboard(name.c_str(), sort, type);
    } else {
        call = stats->FindLeaderboard(name.c_str());
    }

    // clang-format off
    client.await(group, call, LeaderboardFindResult_t::k_iCallback, [reply, name](const void* data, bool failed) {
        const auto* found = static_cast<const LeaderboardFindResult_t*>(data);
        if (failed || found->m_bLeaderboardFound == 0) {
            reply.reject("notFound", "Steam has no leaderboard \"" + name + "\" for the app. Add it in Steamworks, or find it with \"create\".");
            return;
        }
        reply.resolve(std::to_string(found->m_hSteamLeaderboard));
    });
    // clang-format on
}

void SteamStats::uploadScore(SteamLeaderboard_t board, const Json& params, const SteamReply& reply) {
    const std::vector<std::int32_t> details = params.value("details", std::vector<std::int32_t>());
    const ELeaderboardUploadScoreMethod method = params.value("force", false) ? k_ELeaderboardUploadScoreMethodForceUpdate : k_ELeaderboardUploadScoreMethodKeepBest;
    const SteamAPICall_t call = client.getInterfaces().stats->UploadLeaderboardScore(board, method, params.value("score", std::int32_t{0}), details.data(), static_cast<int>(details.size()));

    // clang-format off
    client.await(group, call, LeaderboardScoreUploaded_t::k_iCallback, [reply](const void* data, bool failed) {
        const auto* uploaded = static_cast<const LeaderboardScoreUploaded_t*>(data);
        if (failed || uploaded->m_bSuccess == 0) {
            reply.reject("failed", "Steam did not take the score. Check the connection of Steam and try again.");
            return;
        }
        reply.resolve({{"changed", uploaded->m_bScoreChanged != 0}, {"rank", uploaded->m_nGlobalRankNew}, {"previousRank", uploaded->m_nGlobalRankPrevious}});
    });
    // clang-format on
}

void SteamStats::getEntries(SteamLeaderboard_t board, const Json& params, const SteamReply& reply) {
    const ELeaderboardDataRequest range = readRange(params.value("range", std::string("global")));
    const SteamAPICall_t call = client.getInterfaces().stats->DownloadLeaderboardEntries(board, range, params.value("from", 1), params.value("to", 10));

    // clang-format off
    client.await(group, call, LeaderboardScoresDownloaded_t::k_iCallback, [this, reply](const void* data, bool failed) {
        const auto* downloaded = static_cast<const LeaderboardScoresDownloaded_t*>(data);
        if (failed) {
            reply.reject("failed", "Steam did not download the entries of the leaderboard. Check the connection of Steam and try again.");
            return;
        }
        reply.resolve(readEntries(downloaded->m_hSteamLeaderboardEntries, downloaded->m_cEntryCount));
    });
    // clang-format on
}

SteamStats::Json SteamStats::readEntries(SteamLeaderboardEntries_t entries, int count) const {
    const SteamClient::Interfaces& steam = client.getInterfaces();
    Json list = Json::array();
    std::array<std::int32_t, kMaxDetails> details{};
    for (int index = 0; index < count; ++index) {
        LeaderboardEntry_t entry{};
        if (!steam.stats->GetDownloadedLeaderboardEntry(entries, index, &entry, details.data(), kMaxDetails)) {
            continue;
        }

        const int detailCount = std::min(entry.m_cDetails, kMaxDetails);
        list.push_back({
            {"user", std::to_string(entry.m_steamIDUser.ConvertToUint64())},
            {"name", steam.friends->GetFriendPersonaName(entry.m_steamIDUser)},
            {"rank", entry.m_nGlobalRank},
            {"score", entry.m_nScore},
            {"details", std::vector<std::int32_t>(details.begin(), details.begin() + detailCount)},
        });
    }

    return list;
}

SteamLeaderboard_t SteamStats::readBoard(const Json& params) {
    return std::stoull(params.value("board", std::string("0")));
}

ELeaderboardDataRequest SteamStats::readRange(std::string_view name) {
    if (name == "aroundUser") {
        return k_ELeaderboardDataRequestGlobalAroundUser;
    }
    if (name == "friends") {
        return k_ELeaderboardDataRequestFriends;
    }

    return k_ELeaderboardDataRequestGlobal;
}

} // namespace steam_plugin
