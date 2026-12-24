#include "DeviceLocationReplies.hpp"

namespace device_location_plugin {

DeviceLocationReplies::DeviceLocationReplies(HaylenObject value) : replies(value) {}

void DeviceLocationReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void DeviceLocationReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void DeviceLocationReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace device_location_plugin
