#include "SystemDialogsReplies.hpp"

namespace system_dialogs_plugin {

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

} // namespace system_dialogs_plugin
