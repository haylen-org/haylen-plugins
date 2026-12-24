#include "BluetoothReplies.hpp"

namespace bluetooth_plugin {

BluetoothReplies::BluetoothReplies(HaylenObject value) : replies(value) {}

void BluetoothReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void BluetoothReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void BluetoothReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace bluetooth_plugin
