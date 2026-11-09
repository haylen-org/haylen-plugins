#include "BluetoothBridge.hpp"

namespace bluetooth {

BluetoothBridge::BluetoothBridge(const Services& value) : services(value) {}

void BluetoothBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result, {});
}

void BluetoothBridge::succeedWithBytes(std::uint64_t call, const Json& result, std::span<const std::uint8_t> bytes) const {
    const HaylenBytes buffer{bytes.data(), bytes.size()};
    resolve(call, true, result, std::span(&buffer, 1));
}

void BluetoothBridge::fail(std::uint64_t call, const BluetoothFailure& failure) const {
    resolve(call, false, {{"message", failure.message}, {"code", failure.code}}, {});
}

void BluetoothBridge::emit(std::string_view event, const Json& payload, Delivery delivery) const {
    send(event, payload, delivery, {});
}

void BluetoothBridge::emitWithBytes(std::string_view event, const Json& payload, std::span<const std::uint8_t> bytes, Delivery delivery) const {
    const HaylenBytes buffer{bytes.data(), bytes.size()};
    send(event, payload, delivery, std::span(&buffer, 1));
}

void BluetoothBridge::log(HaylenCoreLogLevel level, std::string_view message) const {
    HaylenCoreLogContext context{};
    context.header.type = HAYLEN_CORE_LOG_CONTEXT_TYPE;
    context.plugin = text("bluetooth");

    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.header.next = &context.header;
    record.level = level;
    record.message = text(message);
    static_cast<const HaylenCoreLogTable*>(services.log.table)->write(services.log.self, &record, nullptr);
}

std::string BluetoothBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString BluetoothBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

void BluetoothBridge::resolve(std::uint64_t call, bool ok, const Json& value, std::span<const HaylenBytes> buffers) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void BluetoothBridge::send(std::string_view event, const Json& payload, Delivery delivery, std::span<const HaylenBytes> buffers) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.buffers = buffers.data();
    sent.buffersCount = buffers.size();
    sent.batched = delivery == Delivery::Batched;
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

} // namespace bluetooth
