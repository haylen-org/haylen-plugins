#pragma once

#include <memory>
#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "AudioPlayerBridge.hpp"
#include "haylen/contract/HaylenContract.h"

namespace audio_player_plugin {

// The player of the system on a desktop, which `windows/SystemPlayer.cpp` makes with the media player of the Windows Runtime and its media controls, and `linux/SystemPlayer.cpp` with the MPRIS interface on the session bus, which shows what the mixer of the app plays, since Linux has no player that every desktop ships.
class SystemPlayer final {
  public:
    explicit SystemPlayer(AudioPlayerBridge value);
    SystemPlayer(const SystemPlayer&) = delete;
    SystemPlayer& operator=(const SystemPlayer&) = delete;
    // Ends the queue and takes the app out of the media controls of the system.
    ~SystemPlayer();

    // Sends the events to another app from now on, which took the player that the process kept.
    void setBridge(const AudioPlayerBridge& value);
    // Whether the player holds a queue that plays on without the app, which the queue of the mixer never does.
    [[nodiscard]] bool outlivesApp() const;

    // Answers a method of the plugin, named without the id of the plugin, with its result, or throws an `AudioPlayerFailure`.
    nlohmann::json handle(std::string_view method, const nlohmann::json& params, std::span<const HaylenBytes> buffers);

  private:
    struct State;

    std::shared_ptr<State> state;
};

} // namespace audio_player_plugin
