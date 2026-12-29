#include "MotionSensorsBridge.hpp"

#include <utility>

namespace motion_sensors_plugin {

MotionSensorsBridge::MotionSensorsBridge(std::shared_ptr<MotionSensorsReplies> engine, const Services& value) : replies(std::move(engine)), services(value) {}

void MotionSensorsBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result);
}

void MotionSensorsBridge::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    resolve(call, false, {{"message", message}, {"code", code}});
}

void MotionSensorsBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

void MotionSensorsBridge::emit(std::string_view event, const Json& payload) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.batched = true;
    replies->emit(sent);
}

HaylenPlatformNativeHandlesHandles MotionSensorsBridge::getHandles() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    if (services.nativeHandles.table != nullptr) {
        static_cast<const HaylenPlatformNativeHandlesTable*>(services.nativeHandles.table)->get(services.nativeHandles.self, &handles);
    }

    return handles;
}

std::string MotionSensorsBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString MotionSensorsBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace motion_sensors_plugin
