#include "HapticFeedbackBridge.hpp"

#include <utility>

namespace haptic_feedback_plugin {

HapticFeedbackBridge::HapticFeedbackBridge(std::shared_ptr<HapticFeedbackReplies> value) : replies(std::move(value)) {}

void HapticFeedbackBridge::resolve(std::uint64_t call, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

HaylenString HapticFeedbackBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace haptic_feedback_plugin
