#pragma once

#include <cstdint>
#include <string_view>

#include <nlohmann/json.hpp>

#include "EpicOnlineServicesBridge.hpp"

namespace epic_online_services_plugin {

// The answer of one call of the Lua API, which a part of the plugin keeps until the call of the SDK that it waits for completes, and which answers exactly once.
class EosReply final {
  public:
    EosReply(EpicOnlineServicesBridge value, std::uint64_t id) : bridge(value), call(id) {}

    void resolve(const nlohmann::json& value) const;

    void reject(std::string_view code, std::string_view message) const;

  private:
    EpicOnlineServicesBridge bridge;
    std::uint64_t call = 0;
};

} // namespace epic_online_services_plugin
