#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "EosClient.hpp"
#include "EosReply.hpp"

namespace epic_online_services_plugin {

// The achievements, the stats and the leaderboards of the product user, which the service keeps and the Developer Portal of Epic defines.
class EosStats final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 5> kMethods{"achievements", "unlockAchievement", "ingestStat", "stats", "leaderboard"};

    EosStats(EosClient& value, std::uint64_t owner) : client(value), group(owner) {}

    void run(std::string_view method, const Json& params, const EosReply& reply);

  private:
    void queryAchievements(const EosReply& reply);
    void readAchievements(const EosReply& reply);
    void unlock(const std::string& id, const EosReply& reply);
    void ingest(const std::string& name, std::int32_t amount, const EosReply& reply);
    void queryStats(std::vector<std::string> names, const EosReply& reply);
    void queryLeaderboard(const std::string& id, const EosReply& reply);
    [[nodiscard]] Json readDefinitions() const;

    EosClient& client;
    std::uint64_t group = 0;
};

} // namespace epic_online_services_plugin
