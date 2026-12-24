#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamBridge.hpp"

namespace steam_plugin {

// The answer of one call of the Lua API, which a part of the plugin keeps until the call of the SDK that it waits for completes, and which answers exactly once.
class SteamReply final {
  public:
    SteamReply(SteamBridge value, std::uint64_t id) : bridge(value), call(id) {}

    void resolve(const nlohmann::json& value) const;

    // Answers with a value whose `{"$bytes": 0}` names the bytes, which travel next to the JSON.
    void resolve(const nlohmann::json& value, std::span<const std::uint8_t> bytes) const;

    void reject(std::string_view code, std::string_view message) const;

  private:
    SteamBridge bridge;
    std::uint64_t call = 0;
};

} // namespace steam_plugin
