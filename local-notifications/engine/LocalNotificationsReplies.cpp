#include "LocalNotificationsReplies.hpp"

namespace local_notifications_plugin {

LocalNotificationsReplies::LocalNotificationsReplies(HaylenObject value) : replies(value) {}

void LocalNotificationsReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void LocalNotificationsReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void LocalNotificationsReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace local_notifications_plugin
