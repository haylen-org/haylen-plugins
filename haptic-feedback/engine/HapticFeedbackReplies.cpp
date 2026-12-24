#include "HapticFeedbackReplies.hpp"

namespace haptic_feedback {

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

void HapticFeedbackReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace haptic_feedback
