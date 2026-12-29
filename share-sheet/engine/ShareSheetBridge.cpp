#include "ShareSheetBridge.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace share_sheet_plugin {

ShareSheetBridge::ShareSheetBridge(std::shared_ptr<ShareSheetReplies> engine, const Services& value) : replies(std::move(engine)), services(value) {}

void ShareSheetBridge::finish(std::uint64_t call, bool shared, std::string_view target) const {
    Json result = {{"shared", shared}};
    if (shared && !target.empty()) {
        result["target"] = target;
    }
    resolve(call, true, result);
}

void ShareSheetBridge::fail(std::uint64_t call, std::string_view code, std::string_view message) const {
    resolve(call, false, {{"message", message}, {"code", code}});
}

bool ShareSheetBridge::hasOwnWindow() const {
    return services.nativeHandles.table != nullptr;
}

HaylenPlatformNativeHandlesHandles ShareSheetBridge::getHandles() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    if (hasOwnWindow()) {
        static_cast<const HaylenPlatformNativeHandlesTable*>(services.nativeHandles.table)->get(services.nativeHandles.self, &handles);
    }

    return handles;
}

bool ShareSheetBridge::canCover() const {
    return services.covers.table != nullptr;
}

HaylenObject ShareSheetBridge::cover() const {
    std::string message;
    // clang-format off
    HaylenError error{&message, [](void* user, HaylenString text, HaylenString) {
        static_cast<std::string*>(user)->assign(text.data, text.size);
    }};
    // clang-format on
    HaylenObject covering{};
    if (static_cast<const HaylenPlatformCoversTable*>(services.covers.table)->cover(services.covers.self, &covering, &error) != HAYLEN_RESULT_OK) {
        throw std::runtime_error(message);
    }

    return covering;
}

void ShareSheetBridge::release(HaylenObject cover) {
    static_cast<const HaylenPlatformCoverTable*>(cover.table)->release(cover.self);
}

// The text may hold bytes that are not UTF-8, such as a name that the system reports, which the JSON replaces, since the text crosses into the engine.
void ShareSheetBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string text = value.dump(-1, ' ', false, Json::error_handler_t::replace);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = {text.data(), text.size()};
    replies->resolve(reply);
}

} // namespace share_sheet_plugin
