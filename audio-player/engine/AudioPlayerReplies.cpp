#include "AudioPlayerReplies.hpp"

namespace audio_player_plugin {

AudioPlayerReplies::AudioPlayerReplies(HaylenObject value) : replies(value) {}

void AudioPlayerReplies::close() {
    const std::lock_guard lock(mutex);
    replies = {};
}

void AudioPlayerReplies::resolve(const HaylenPlatformNativeRepliesReply& reply) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->resolve(replies.self, &reply, nullptr);
    }
}

void AudioPlayerReplies::emit(const HaylenPlatformNativeRepliesEvent& event) {
    const std::lock_guard lock(mutex);
    if (replies.table != nullptr) {
        static_cast<const HaylenPlatformNativeRepliesTable*>(replies.table)->emit(replies.self, &event, nullptr);
    }
}

} // namespace audio_player_plugin
