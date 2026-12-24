#pragma once

#include <mutex>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace audio_player_plugin {

// The way from the plugin to the engine that its part joined: the answers and the events go to the native replies of that engine alone, from any thread, until the engine stops. Whoever still holds it later, such as a callback of the system, answers nobody.
class AudioPlayerReplies final {
  public:
    explicit AudioPlayerReplies(HaylenObject value);
    AudioPlayerReplies(const AudioPlayerReplies&) = delete;
    AudioPlayerReplies& operator=(const AudioPlayerReplies&) = delete;

    // Waits for the answer in flight on another thread, and nothing reaches the engine after it returns.
    void close();

    void resolve(const HaylenPlatformNativeRepliesReply& reply);
    void emit(const HaylenPlatformNativeRepliesEvent& event);

  private:
    std::mutex mutex;
    HaylenObject replies;
};

} // namespace audio_player_plugin
