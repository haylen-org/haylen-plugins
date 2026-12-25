#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "PushNotificationsReplies.hpp"
#include "haylen/contract/HaylenContract.h"

namespace push_notifications_plugin {

// The way back to the app: the answers of calls and the events of the plugin, written as JSON, from any thread, until the engine that the part joined stops.
class PushNotificationsBridge final {
  public:
    using Json = nlohmann::json;

    explicit PushNotificationsBridge(std::shared_ptr<PushNotificationsReplies> value);

    void succeed(std::uint64_t call, const Json& result) const;
    // Fails a call with its sentence, its code and its data, which is null when it has none.
    void fail(std::uint64_t call, std::string_view message, std::string_view code, const Json& data = nullptr) const;
    // Sends an event that waits for the first listener of its name, and for the next app while no app runs.
    void emit(std::string_view event, const Json& payload) const;

  private:
    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    void resolve(std::uint64_t call, bool ok, const Json& value) const;

    std::shared_ptr<PushNotificationsReplies> replies;
};

} // namespace push_notifications_plugin
