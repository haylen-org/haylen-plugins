#include "DeviceMicrophoneReplies.hpp"

namespace device_microphone_plugin {

DeviceMicrophoneReplies::DeviceMicrophoneReplies(HaylenObject value) : replies(value) {}

void DeviceMicrophoneReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void DeviceMicrophoneReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void DeviceMicrophoneReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace device_microphone_plugin
