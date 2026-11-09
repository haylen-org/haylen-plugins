#include "ShareBridge.hpp"

namespace share {

ShareBridge::ShareBridge(const Services& value) : services(value) {}

void ShareBridge::resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void ShareBridge::emit(std::string_view event, std::string_view json, Delivery delivery, std::span<const HaylenBytes> buffers) const {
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

HaylenPlatformDesktopNativeWindow ShareBridge::getWindow() const {
    HaylenPlatformDesktopNativeWindow window{};
    window.header.type = HAYLEN_PLATFORM_DESKTOP_NATIVE_WINDOW_TYPE;
    static_cast<const HaylenPlatformDesktopTable*>(services.desktop.table)->getNativeWindow(services.desktop.self, &window);
    return window;
}

HaylenObject ShareBridge::cover() const {
    return static_cast<const HaylenPlatformCoversTable*>(services.covers.table)->cover(services.covers.self);
}

void ShareBridge::release(HaylenObject cover) {
    static_cast<const HaylenPlatformCoverTable*>(cover.table)->release(cover.self);
}

HaylenString ShareBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace share
