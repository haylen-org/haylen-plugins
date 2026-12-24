#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamClient.hpp"
#include "SteamReply.hpp"

namespace steam_plugin {

// The achievements, the stats and the leaderboards of the user, which Steam loads before the app starts and keeps until the app stores them.
class SteamStats final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 11> kMethods{
        "achievements", "unlockAchievement", "clearAchievement", "achievementProgress", "stat", "setStat", "storeStats", "resetStats", "findLeaderboard", "uploadScore", "leaderboardEntries",
    };

    SteamStats(SteamClient& value, std::uint64_t owner) : client(value), group(owner) {}

    void run(std::string_view method, const Json& params, const SteamReply& reply);

  private:
    static constexpr int kMaxDetails = 64;

    [[nodiscard]] Json getAchievements() const;
    void getStat(const std::string& name, const Json& params, const SteamReply& reply) const;
    void setStat(const std::string& name, const Json& params, const SteamReply& reply) const;
    void findLeaderboard(const std::string& name, const Json& params, const SteamReply& reply);
    void uploadScore(SteamLeaderboard_t board, const Json& params, const SteamReply& reply);
    void getEntries(SteamLeaderboard_t board, const Json& params, const SteamReply& reply);
    [[nodiscard]] Json readEntries(SteamLeaderboardEntries_t entries, int count) const;
    [[nodiscard]] static SteamLeaderboard_t readBoard(const Json& params);
    [[nodiscard]] static ELeaderboardDataRequest readRange(std::string_view name);

    SteamClient& client;
    std::uint64_t group = 0;
};

} // namespace steam_plugin
