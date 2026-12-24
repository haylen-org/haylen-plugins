#include "SystemDialogsReplies.hpp"

namespace system_dialogs {

SystemDialogsReplies::SystemDialogsReplies(HaylenObject value) : replies(value) {}

void SystemDialogsReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void SystemDialogsReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void SystemDialogsReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace system_dialogs
