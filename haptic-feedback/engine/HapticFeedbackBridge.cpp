#include "HapticFeedbackBridge.hpp"

namespace haptic_feedback {

HapticFeedbackBridge::HapticFeedbackBridge(const Services& value) : services(value) {}

void HapticFeedbackBridge::resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void HapticFeedbackBridge::emit(std::string_view event, std::string_view json, Delivery delivery, std::span<const HaylenBytes> buffers) const {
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

HaylenString HapticFeedbackBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace haptic_feedback
