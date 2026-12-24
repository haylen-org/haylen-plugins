#include "WebViewReplies.hpp"

namespace webview_plugin {

WebViewReplies::WebViewReplies(HaylenObject value) : replies(value) {}

void WebViewReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void WebViewReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

} // namespace webview_plugin
