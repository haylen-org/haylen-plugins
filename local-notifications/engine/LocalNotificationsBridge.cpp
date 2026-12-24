#include "LocalNotificationsBridge.hpp"

#include <utility>

#include "haylen/contract/c/HaylenPlatform.h"

namespace local_notifications_plugin {

LocalNotificationsBridge::LocalNotificationsBridge(std::shared_ptr<LocalNotificationsReplies> value) : replies(std::move(value)) {}

void LocalNotificationsBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result);
}

void LocalNotificationsBridge::fail(std::uint64_t call, std::string_view message, std::string_view code, const Json& data) const {
    Json failure = {{"message", message}, {"code", code}};
    if (!data.is_null()) {
        failure["data"] = data;
    }
    resolve(call, false, failure);
}

void LocalNotificationsBridge::emit(std::string_view event, const Json& payload) const {
    send(event, payload, false);
}

void LocalNotificationsBridge::emitRetained(std::string_view event, const Json& payload) const {
    send(event, payload, true);
}

std::string LocalNotificationsBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString LocalNotificationsBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

void LocalNotificationsBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

void LocalNotificationsBridge::send(std::string_view event, const Json& payload, bool retained) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.retain = retained;
    sent.keep = retained;
    replies->emit(sent);
}

} // namespace local_notifications_plugin
