#include "MotionSensorsBridge.hpp"

namespace motion_sensors {

MotionSensorsBridge::MotionSensorsBridge(const Services& value) : services(value) {}

void MotionSensorsBridge::resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void MotionSensorsBridge::emit(std::string_view event, std::string_view json, Delivery delivery, std::span<const HaylenBytes> buffers) const {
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

HaylenPlatformNativeHandlesHandles MotionSensorsBridge::getHandles() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(services.nativeHandles.table)->get(services.nativeHandles.self, &handles);
    return handles;
}

HaylenString MotionSensorsBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace motion_sensors
