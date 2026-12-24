#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamClient.hpp"
#include "SteamReply.hpp"

namespace steam_plugin {

// The files of the user in Steam Cloud, which Steam keeps for the app on every machine of the user and which the app reads and writes whole without blocking the frame.
class SteamCloud final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 4> kMethods{"cloudWrite", "cloudRead", "cloudDelete", "cloudFiles"};

    SteamCloud(SteamClient& value, std::uint64_t owner) : client(value), group(owner) {}

    void run(std::string_view method, const Json& params, std::span<const HaylenBytes> buffers, const SteamReply& reply);

  private:
    void write(const std::string& name, const Json& params, std::span<const HaylenBytes> buffers, const SteamReply& reply);
    void read(const std::string& name, const SteamReply& reply);
    [[nodiscard]] Json getFiles() const;

    SteamClient& client;
    std::uint64_t group = 0;
};

} // namespace steam_plugin
