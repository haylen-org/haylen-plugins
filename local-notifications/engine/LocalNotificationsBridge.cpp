#include "LocalNotificationsBridge.hpp"

namespace local_notifications {

LocalNotificationsBridge::LocalNotificationsBridge(const Services& value) : services(value) {}

void LocalNotificationsBridge::resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void LocalNotificationsBridge::emit(std::string_view event, std::string_view json, Delivery delivery, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.buffers = buffers.data();
    sent.buffersCount = buffers.size();
    sent.retain = delivery == Delivery::Retained;
    sent.batched = delivery == Delivery::Batched;
    sent.keep = sent.retain;
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

void LocalNotificationsBridge::log(HaylenCoreLogLevel level, std::string_view message) const {
    HaylenCoreLogContext context{};
    context.header.type = HAYLEN_CORE_LOG_CONTEXT_TYPE;
    context.plugin = text("local-notifications");

    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.header.next = &context.header;
    record.level = level;
    record.message = text(message);
    static_cast<const HaylenCoreLogTable*>(services.log.table)->write(services.log.self, &record, nullptr);
}

HaylenString LocalNotificationsBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace local_notifications
