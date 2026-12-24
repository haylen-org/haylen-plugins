#include "EpicOnlineServicesBridge.hpp"

namespace epic_online_services_plugin {

EpicOnlineServicesBridge::EpicOnlineServicesBridge(const Services& value) : services(value) {}

void EpicOnlineServicesBridge::resolve(std::uint64_t call, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void EpicOnlineServicesBridge::emit(std::string_view event, std::string_view json, Delivery delivery) const {
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.retain = delivery == Delivery::Retained;
    sent.keep = sent.retain;
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

HaylenString EpicOnlineServicesBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace epic_online_services_plugin
