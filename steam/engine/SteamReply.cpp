#include "SteamReply.hpp"

#include <array>
#include <string>

namespace steam_plugin {

void SteamReply::resolve(const nlohmann::json& value) const {
    const std::string json = value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    bridge.resolve(call, true, json);
}

void SteamReply::resolve(const nlohmann::json& value, std::span<const std::uint8_t> bytes) const {
    const std::string json = value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    const std::array<HaylenBytes, 1> buffers{{{bytes.data(), bytes.size()}}};
    bridge.resolve(call, true, json, buffers);
}

void SteamReply::reject(std::string_view code, std::string_view message) const {
    const nlohmann::json failure{{"code", code}, {"message", message}};
    bridge.resolve(call, false, failure.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

} // namespace steam_plugin
