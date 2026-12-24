#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "SystemPlayer.hpp"
#include "haylen/contract/HaylenContract.h"

namespace audio_player_plugin {

// The process part of the Audio Player plugin, a plugin of the process scope from the library of the engine part, which starts before the first app and outlives every engine. It keeps the player of the system with its queue between two apps, so the queue plays on while an app restarts, and nothing else: each engine part holds the player while its app runs.
class AudioPlayerProcess final {
  public:
    // The table of the service `audio-player.KeptPlayer`, which only the engine part of this plugin calls, on the frame thread. A kept player belongs to the process part until the next app takes it.
    struct KeptPlayerTable {
        void (*keep)(void* self, SystemPlayer* player);
        SystemPlayer* (*take)(void* self);
    };

    static constexpr const char* kKeptPlayer = "audio-player.KeptPlayer";

    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static HaylenString text(std::string_view value);
    static void stopProcess(void* self);
    static void release(void* self);
    static void keep(void* self, SystemPlayer* player);
    static SystemPlayer* take(void* self);

    static const KeptPlayerTable kKeptPlayerTable;

    std::array<HaylenServiceProvision, 1> provisions{};
    std::unique_ptr<SystemPlayer> player;
};

} // namespace audio_player_plugin
