#include "PushNotificationsBridge.hpp"

#include <utility>

#include "haylen/contract/c/HaylenPlatform.h"

namespace push_notifications_plugin {

PushNotificationsBridge::PushNotificationsBridge(std::shared_ptr<PushNotificationsReplies> value) : replies(std::move(value)) {}

void PushNotificationsBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result);
}

void PushNotificationsBridge::fail(std::uint64_t call, std::string_view message, std::string_view code, const Json& data) const {
    Json failure = {{"message", message}, {"code", code}};
    if (!data.is_null()) {
        failure["data"] = data;
    }
    resolve(call, false, failure);
}

void PushNotificationsBridge::emit(std::string_view event, const Json& payload) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.retain = true;
    sent.keep = true;
    replies->emit(sent);
}

std::string PushNotificationsBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString PushNotificationsBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

void PushNotificationsBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

} // namespace push_notifications_plugin
