#include "PushNotificationsReplies.hpp"

namespace push_notifications_plugin {

PushNotificationsReplies::PushNotificationsReplies(HaylenObject value) : replies(value) {}

void PushNotificationsReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void PushNotificationsReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void PushNotificationsReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace push_notifications_plugin
