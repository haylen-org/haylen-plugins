#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include <nlohmann/json.hpp>

#include "AudioPlayerBridge.hpp"
#include "SystemPlayer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace audio_player_plugin {

// The desktop half of the Audio Player plugin for one engine, which answers the methods of the plugin on the frame thread with the player of the system, whose events reach the app from any thread. It takes the player that the process kept from the app before, and hands a player whose queue plays on to the process as it ends.
class AudioPlayerPlugin final {
  public:
    static constexpr std::array<std::string_view, 17> kMethods{
        "audio-player.attach", "audio-player.setQueue", "audio-player.add", "audio-player.remove", "audio-player.move", "audio-player.play", "audio-player.pause", "audio-player.stop", "audio-player.seek", "audio-player.skipTo", "audio-player.next", "audio-player.previous", "audio-player.setRate", "audio-player.setRepeat", "audio-player.setShuffle", "audio-player.showMixer", "audio-player.hideMixer",
    };

    // The service `audio-player.KeptPlayer` is empty for an embedded app, whose player ends with it and which never hears of the player of the app around it.
    AudioPlayerPlugin(AudioPlayerBridge value, HaylenObject kept);
    AudioPlayerPlugin(const AudioPlayerPlugin&) = delete;
    AudioPlayerPlugin& operator=(const AudioPlayerPlugin&) = delete;
    ~AudioPlayerPlugin();

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every method answers before a cancel of the app matters.
    void cancel(std::uint64_t call) const;

  private:
    AudioPlayerBridge bridge;
    HaylenObject keptPlayer;
    std::unique_ptr<SystemPlayer> player;
};

} // namespace audio_player_plugin
