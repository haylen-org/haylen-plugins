#include "WebViewBridge.hpp"

#include <utility>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace webview_plugin {

WebViewBridge::WebViewBridge(std::shared_ptr<WebViewReplies> engine, HaylenObject processLog) : replies(std::move(engine)), log(processLog) {}

void WebViewBridge::succeed(std::uint64_t call, const nlohmann::json& value) const {
    resolve(call, true, value);
}

void WebViewBridge::fail(std::uint64_t call, std::string_view message, std::string_view code, const nlohmann::json& data) const {
    nlohmann::json failure{{"message", message}, {"code", code}};
    if (!data.is_null()) {
        failure["data"] = data;
    }

    resolve(call, false, failure);
}

void WebViewBridge::resolve(std::uint64_t call, bool ok, const nlohmann::json& value) const {
    const std::string json = value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

void WebViewBridge::logError(std::string_view message) const noexcept {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = HAYLEN_CORE_LOG_LEVEL_ERROR;
    record.message = text(message);
    static_cast<const HaylenCoreLogTable*>(log.table)->write(log.self, &record, nullptr);
}

HaylenString WebViewBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace webview_plugin
