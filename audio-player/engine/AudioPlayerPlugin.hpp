#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "AudioPlayerBridge.hpp"
#include "SystemPlayer.hpp"

namespace audio_player {

// The desktop half of the Audio Player plugin, which answers the methods of the plugin on the frame thread with the player of the system and sends its events from any thread. The plugin lives for the process, so the queue keeps playing while apps restart.
class AudioPlayerPlugin final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 17> kMethods{
        "audio-player.attach", "audio-player.setQueue", "audio-player.add", "audio-player.remove", "audio-player.move", "audio-player.play", "audio-player.pause", "audio-player.stop", "audio-player.seek", "audio-player.skipTo", "audio-player.next", "audio-player.previous", "audio-player.setRate", "audio-player.setRepeat", "audio-player.setShuffle", "audio-player.showMixer", "audio-player.hideMixer",
    };

    explicit AudioPlayerPlugin(AudioPlayerBridge value);

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every method answers before a cancel of the app matters.
    void cancel(std::uint64_t call) const;

    // Sends the event `audio-player.<event>` to the app, from any thread.
    void emit(std::string_view event, const Json& payload) const;

    // The bytes of the buffer of the call that `{"$bytes": N}` names, or none for any other value.
    [[nodiscard]] static std::vector<std::byte> readBytes(const Json& value, std::span<const HaylenBytes> buffers);

  private:
    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);

    AudioPlayerBridge bridge;
    SystemPlayer player;
};

} // namespace audio_player
