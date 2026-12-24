#include "EosStats.hpp"

#include <utility>

namespace epic_online_services_plugin {

void EosStats::run(std::string_view method, const Json& params, const EosReply& reply) {
    if (method == "achievements") {
        queryAchievements(reply);
    } else if (method == "unlockAchievement") {
        unlock(params.at("id").get<std::string>(), reply);
    } else if (method == "ingestStat") {
        ingest(params.at("name").get<std::string>(), params.at("amount").get<std::int32_t>(), reply);
    } else if (method == "stats") {
        queryStats(params.at("names").get<std::vector<std::string>>(), reply);
    } else if (method == "leaderboard") {
        queryLeaderboard(params.at("id").get<std::string>(), reply);
    }
}

// The definitions of the product come first, and the state of the user then joins each of them.
void EosStats::queryAchievements(const EosReply& reply) {
    EOS_Achievements_QueryDefinitionsOptions options{};
    options.ApiVersion = EOS_ACHIEVEMENTS_QUERYDEFINITIONS_API_LATEST;
    options.LocalUserId = client.getUser().product;
    // clang-format off
    void* pending = client.await<EOS_Achievements_OnQueryDefinitionsCompleteCallbackInfo>(group, [this, reply](const void* data) {
        const auto& queried = *static_cast<const EOS_Achievements_OnQueryDefinitionsCompleteCallbackInfo*>(data);
        if (queried.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not read the achievements of the product: " + client.describe(queried.ResultCode) + ".");
            return;
        }

        readAchievements(reply);
    });
    // clang-format on
    client.getApi().achievementsQueryDefinitions(client.getInterfaces().achievements, &options, pending, &EosClient::complete<EOS_Achievements_OnQueryDefinitionsCompleteCallbackInfo>);
}

void EosStats::readAchievements(const EosReply& reply) {
    EOS_Achievements_QueryPlayerAchievementsOptions options{};
    options.ApiVersion = EOS_ACHIEVEMENTS_QUERYPLAYERACHIEVEMENTS_API_LATEST;
    options.TargetUserId = client.getUser().product;
    options.LocalUserId = client.getUser().product;
    // clang-format off
    void* pending = client.await<EOS_Achievements_OnQueryPlayerAchievementsCompleteCallbackInfo>(group, [this, reply](const void* data) {
        const auto& queried = *static_cast<const EOS_Achievements_OnQueryPlayerAchievementsCompleteCallbackInfo*>(data);
        if (queried.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not read the achievements of the user: " + client.describe(queried.ResultCode) + ".");
            return;
        }

        const EosApi& api = client.getApi();
        Json list = readDefinitions();
        EOS_Achievements_GetPlayerAchievementCountOptions countOptions{};
        countOptions.ApiVersion = EOS_ACHIEVEMENTS_GETPLAYERACHIEVEMENTCOUNT_API_LATEST;
        countOptions.UserId = client.getUser().product;
        const std::uint32_t count = api.achievementsGetPlayerAchievementCount(client.getInterfaces().achievements, &countOptions);
        for (std::uint32_t index = 0; index < count; ++index) {
            EOS_Achievements_CopyPlayerAchievementByIndexOptions copyOptions{};
            copyOptions.ApiVersion = EOS_ACHIEVEMENTS_COPYPLAYERACHIEVEMENTBYINDEX_API_LATEST;
            copyOptions.TargetUserId = client.getUser().product;
            copyOptions.LocalUserId = client.getUser().product;
            copyOptions.AchievementIndex = index;
            EOS_Achievements_PlayerAchievement* achievement = nullptr;
            if (api.achievementsCopyPlayerAchievementByIndex(client.getInterfaces().achievements, &copyOptions, &achievement) != EOS_EResult::EOS_Success || achievement == nullptr) {
                continue;
            }

            for (Json& entry : list) {
                if (entry["id"] == achievement->AchievementId) {
                    const bool unlocked = achievement->UnlockTime != EOS_ACHIEVEMENTS_ACHIEVEMENT_UNLOCKTIME_UNDEFINED;
                    entry["progress"] = achievement->Progress;
                    entry["unlocked"] = unlocked;
                    entry["unlockTime"] = unlocked ? Json(achievement->UnlockTime) : Json(nullptr);
                }
            }
            api.achievementsPlayerAchievementRelease(achievement);
        }
        reply.resolve(list);
    });
    // clang-format on
    client.getApi().achievementsQueryPlayerAchievements(client.getInterfaces().achievements, &options, pending, &EosClient::complete<EOS_Achievements_OnQueryPlayerAchievementsCompleteCallbackInfo>);
}

EosStats::Json EosStats::readDefinitions() const {
    const EosApi& api = client.getApi();
    Json list = Json::array();
    EOS_Achievements_GetAchievementDefinitionCountOptions countOptions{};
    countOptions.ApiVersion = EOS_ACHIEVEMENTS_GETACHIEVEMENTDEFINITIONCOUNT_API_LATEST;
    const std::uint32_t count = api.achievementsGetAchievementDefinitionCount(client.getInterfaces().achievements, &countOptions);
    for (std::uint32_t index = 0; index < count; ++index) {
        EOS_Achievements_CopyAchievementDefinitionV2ByIndexOptions copyOptions{};
        copyOptions.ApiVersion = EOS_ACHIEVEMENTS_COPYACHIEVEMENTDEFINITIONV2BYINDEX_API_LATEST;
        copyOptions.AchievementIndex = index;
        EOS_Achievements_DefinitionV2* definition = nullptr;
        if (api.achievementsCopyAchievementDefinitionV2ByIndex(client.getInterfaces().achievements, &copyOptions, &definition) != EOS_EResult::EOS_Success || definition == nullptr) {
            continue;
        }

        const auto text = [](const char* value) { return std::string(value != nullptr ? value : ""); };
        list.push_back({
            {"id", text(definition->AchievementId)},
            {"title", text(definition->UnlockedDisplayName)},
            {"description", text(definition->UnlockedDescription)},
            {"lockedTitle", text(definition->LockedDisplayName)},
            {"lockedDescription", text(definition->LockedDescription)},
            {"hidden", definition->bIsHidden == EOS_TRUE},
            {"progress", 0.0},
            {"unlocked", false},
            {"unlockTime", nullptr},
        });
        api.achievementsDefinitionV2Release(definition);
    }

    return list;
}

void EosStats::unlock(const std::string& id, const EosReply& reply) {
    std::array<const char*, 1> ids{id.c_str()};
    EOS_Achievements_UnlockAchievementsOptions options{};
    options.ApiVersion = EOS_ACHIEVEMENTS_UNLOCKACHIEVEMENTS_API_LATEST;
    options.UserId = client.getUser().product;
    options.AchievementIds = ids.data();
    options.AchievementsCount = static_cast<std::uint32_t>(ids.size());
    // clang-format off
    void* pending = client.await<EOS_Achievements_OnUnlockAchievementsCompleteCallbackInfo>(group, [this, reply, id](const void* data) {
        const auto& unlocked = *static_cast<const EOS_Achievements_OnUnlockAchievementsCompleteCallbackInfo*>(data);
        if (unlocked.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not unlock the achievement \"" + id + "\": " + client.describe(unlocked.ResultCode) + ". Check that the Developer Portal of Epic defines it.");
            return;
        }

        reply.resolve(true);
    });
    // clang-format on
    client.getApi().achievementsUnlockAchievements(client.getInterfaces().achievements, &options, pending, &EosClient::complete<EOS_Achievements_OnUnlockAchievementsCompleteCallbackInfo>);
}

// A stat of the service grows by what the app ingests, by the aggregation that the Developer Portal of Epic gives it, such as a sum or the largest value.
void EosStats::ingest(const std::string& name, std::int32_t amount, const EosReply& reply) {
    EOS_Stats_IngestData data{};
    data.ApiVersion = EOS_STATS_INGESTDATA_API_LATEST;
    data.StatName = name.c_str();
    data.IngestAmount = amount;
    EOS_Stats_IngestStatOptions options{};
    options.ApiVersion = EOS_STATS_INGESTSTAT_API_LATEST;
    options.LocalUserId = client.getUser().product;
    options.TargetUserId = client.getUser().product;
    options.Stats = &data;
    options.StatsCount = 1;
    // clang-format off
    void* pending = client.await<EOS_Stats_IngestStatCompleteCallbackInfo>(group, [this, reply, name](const void* result) {
        const auto& ingested = *static_cast<const EOS_Stats_IngestStatCompleteCallbackInfo*>(result);
        if (ingested.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not take the stat \"" + name + "\": " + client.describe(ingested.ResultCode) + ".");
            return;
        }

        reply.resolve(true);
    });
    // clang-format on
    client.getApi().statsIngestStat(client.getInterfaces().stats, &options, pending, &EosClient::complete<EOS_Stats_IngestStatCompleteCallbackInfo>);
}

void EosStats::queryStats(std::vector<std::string> names, const EosReply& reply) {
    std::vector<const char*> pointers;
    pointers.reserve(names.size());
    for (const std::string& name : names) {
        pointers.push_back(name.c_str());
    }

    EOS_Stats_QueryStatsOptions options{};
    options.ApiVersion = EOS_STATS_QUERYSTATS_API_LATEST;
    options.LocalUserId = client.getUser().product;
    options.TargetUserId = client.getUser().product;
    options.StartTime = EOS_STATS_TIME_UNDEFINED;
    options.EndTime = EOS_STATS_TIME_UNDEFINED;
    options.StatNames = pointers.data();
    options.StatNamesCount = static_cast<std::uint32_t>(pointers.size());
    // clang-format off
    void* pending = client.await<EOS_Stats_OnQueryStatsCompleteCallbackInfo>(group, [this, reply, names](const void* result) {
        const auto& queried = *static_cast<const EOS_Stats_OnQueryStatsCompleteCallbackInfo*>(result);
        if (queried.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not read the stats: " + client.describe(queried.ResultCode) + ".");
            return;
        }

        Json values = Json::object();
        for (const std::string& name : names) {
            EOS_Stats_CopyStatByNameOptions copyOptions{};
            copyOptions.ApiVersion = EOS_STATS_COPYSTATBYNAME_API_LATEST;
            copyOptions.TargetUserId = client.getUser().product;
            copyOptions.Name = name.c_str();
            EOS_Stats_Stat* stat = nullptr;
            if (client.getApi().statsCopyStatByName(client.getInterfaces().stats, &copyOptions, &stat) == EOS_EResult::EOS_Success && stat != nullptr) {
                values[name] = stat->Value;
                client.getApi().statsStatRelease(stat);
            }
        }
        reply.resolve(values);
    });
    // clang-format on
    client.getApi().statsQueryStats(client.getInterfaces().stats, &options, pending, &EosClient::complete<EOS_Stats_OnQueryStatsCompleteCallbackInfo>);
}

void EosStats::queryLeaderboard(const std::string& id, const EosReply& reply) {
    EOS_Leaderboards_QueryLeaderboardRanksOptions options{};
    options.ApiVersion = EOS_LEADERBOARDS_QUERYLEADERBOARDRANKS_API_LATEST;
    options.LeaderboardId = id.c_str();
    options.LocalUserId = client.getUser().product;
    // clang-format off
    void* pending = client.await<EOS_Leaderboards_OnQueryLeaderboardRanksCompleteCallbackInfo>(group, [this, reply, id](const void* result) {
        const auto& queried = *static_cast<const EOS_Leaderboards_OnQueryLeaderboardRanksCompleteCallbackInfo*>(result);
        if (queried.ResultCode != EOS_EResult::EOS_Success) {
            reply.reject("failed", "Epic Online Services did not read the leaderboard \"" + id + "\": " + client.describe(queried.ResultCode) + ".");
            return;
        }

        const EosApi& api = client.getApi();
        Json entries = Json::array();
        EOS_Leaderboards_GetLeaderboardRecordCountOptions countOptions{};
        countOptions.ApiVersion = EOS_LEADERBOARDS_GETLEADERBOARDRECORDCOUNT_API_LATEST;
        const std::uint32_t count = api.leaderboardsGetLeaderboardRecordCount(client.getInterfaces().leaderboards, &countOptions);
        for (std::uint32_t index = 0; index < count; ++index) {
            EOS_Leaderboards_CopyLeaderboardRecordByIndexOptions copyOptions{};
            copyOptions.ApiVersion = EOS_LEADERBOARDS_COPYLEADERBOARDRECORDBYINDEX_API_LATEST;
            copyOptions.LeaderboardRecordIndex = index;
            EOS_Leaderboards_LeaderboardRecord* record = nullptr;
            if (api.leaderboardsCopyLeaderboardRecordByIndex(client.getInterfaces().leaderboards, &copyOptions, &record) != EOS_EResult::EOS_Success || record == nullptr) {
                continue;
            }

            entries.push_back({
                {"rank", record->Rank},
                {"score", record->Score},
                {"user", client.toText(record->UserId)},
                {"name", record->UserDisplayName != nullptr ? record->UserDisplayName : ""},
            });
            api.leaderboardsLeaderboardRecordRelease(record);
        }
        reply.resolve(entries);
    });
    // clang-format on
    client.getApi().leaderboardsQueryLeaderboardRanks(client.getInterfaces().leaderboards, &options, pending, &EosClient::complete<EOS_Leaderboards_OnQueryLeaderboardRanksCompleteCallbackInfo>);
}

} // namespace epic_online_services_plugin
