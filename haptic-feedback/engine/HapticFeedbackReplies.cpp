#include "HapticFeedbackReplies.hpp"

namespace haptic_feedback_plugin {

HapticFeedbackReplies::HapticFeedbackReplies(HaylenObject value) : replies(value) {}

void HapticFeedbackReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void HapticFeedbackReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

} // namespace haptic_feedback_plugin
