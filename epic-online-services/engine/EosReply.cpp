#include "EosReply.hpp"

#include <string>

namespace epic_online_services_plugin {

void EosReply::resolve(const nlohmann::json& value) const {
    const std::string json = value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    bridge.resolve(call, true, json);
}

void EosReply::reject(std::string_view code, std::string_view message) const {
    const nlohmann::json failure{{"code", code}, {"message", message}};
    bridge.resolve(call, false, failure.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
}

} // namespace epic_online_services_plugin
