#include "SystemDialogsBridge.hpp"

#include <utility>

namespace system_dialogs_plugin {

SystemDialogsBridge::SystemDialogsBridge(std::shared_ptr<SystemDialogsReplies> engine, const Services& value) : replies(std::move(engine)), services(value) {}

void SystemDialogsBridge::button(std::uint64_t call, std::size_t number) const {
    resolve(call, true, number);
}

void SystemDialogsBridge::files(std::uint64_t call, const std::vector<File>& picked) const {
    Json list = Json::array();
    for (const File& file : picked) {
        list.push_back(describe(file));
    }
    resolve(call, true, list);
}

void SystemDialogsBridge::saved(std::uint64_t call, const File& file) const {
    resolve(call, true, describe(file));
}

void SystemDialogsBridge::folder(std::uint64_t call, std::string_view path) const {
    resolve(call, true, path);
}

void SystemDialogsBridge::dismissed(std::uint64_t call) const {
    resolve(call, true, nullptr);
}

void SystemDialogsBridge::fail(std::uint64_t call, std::string_view code, std::string_view message, const nlohmann::json& data) const {
    Json failure{{"message", message}, {"code", code}};
    if (!data.is_null()) {
        failure["data"] = data;
    }

    resolve(call, false, failure);
}

bool SystemDialogsBridge::hasOwnWindow() const {
    return services.nativeHandles.table != nullptr;
}

HaylenPlatformNativeHandlesHandles SystemDialogsBridge::getHandles() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    if (hasOwnWindow()) {
        static_cast<const HaylenPlatformNativeHandlesTable*>(services.nativeHandles.table)->get(services.nativeHandles.self, &handles);
    }

    return handles;
}

// A path of Linux may hold bytes that are not UTF-8, which the JSON replaces, since the text crosses into the engine.
void SystemDialogsBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string text = value.dump(-1, ' ', false, Json::error_handler_t::replace);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = {text.data(), text.size()};
    replies->resolve(reply);
}

SystemDialogsBridge::Json SystemDialogsBridge::describe(const File& file) {
    return {{"name", file.name}, {"path", file.path}};
}

} // namespace system_dialogs_plugin
