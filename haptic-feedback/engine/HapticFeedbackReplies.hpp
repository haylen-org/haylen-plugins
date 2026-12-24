#pragma once

#include <mutex>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace haptic_feedback_plugin {

// The way from the plugin to the engine that its part joined: the answers go to the native replies of that engine alone, from any thread, until the engine stops. Whoever still holds it later, such as a callback of the system, answers nobody.
class HapticFeedbackReplies final {
  public:
    explicit HapticFeedbackReplies(HaylenObject value);
    HapticFeedbackReplies(const HapticFeedbackReplies&) = delete;
    HapticFeedbackReplies& operator=(const HapticFeedbackReplies&) = delete;

    // Waits for the answer in flight on another thread, and nothing reaches the engine after it returns.
    void close();

    void resolve(const HaylenPlatformNativeRepliesReply& reply);

  private:
    std::mutex mutex;
    HaylenObject replies;
};

} // namespace haptic_feedback_plugin
