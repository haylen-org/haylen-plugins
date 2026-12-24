#include "MotionSensorsReplies.hpp"

namespace motion_sensors_plugin {

MotionSensorsReplies::MotionSensorsReplies(HaylenObject value) : replies(value) {}

void MotionSensorsReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void MotionSensorsReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void MotionSensorsReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace motion_sensors_plugin
