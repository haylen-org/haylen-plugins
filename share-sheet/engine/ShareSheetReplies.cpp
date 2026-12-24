#include "ShareSheetReplies.hpp"

namespace share_sheet {

ShareSheetReplies::ShareSheetReplies(HaylenObject value) : replies(value) {}

void ShareSheetReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void ShareSheetReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void ShareSheetReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace share_sheet
