#include "ExternalLinksReplies.hpp"

namespace external_links_plugin {

ExternalLinksReplies::ExternalLinksReplies(HaylenObject value) : replies(value) {}

void ExternalLinksReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void ExternalLinksReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

} // namespace external_links_plugin
