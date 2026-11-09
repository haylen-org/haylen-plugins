#pragma once

#include <memory>
#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "haylen/contract/HaylenContract.h"

namespace audio_player {

class AudioPlayerPlugin;

// The player of the system on a desktop, which `windows/SystemPlayer.cpp` makes with the media player of the Windows Runtime and its media controls, and `linux/SystemPlayer.cpp` with the MPRIS interface on the session bus, which shows what the mixer of the app plays, since Linux has no player that every desktop ships.
class SystemPlayer final {
  public:
    explicit SystemPlayer(const AudioPlayerPlugin& owner);
    ~SystemPlayer();

    SystemPlayer(const SystemPlayer&) = delete;
    SystemPlayer& operator=(const SystemPlayer&) = delete;

    // Answers a method of the plugin, named without the id of the plugin, with its result, or throws an `AudioPlayerFailure`.
    nlohmann::json handle(std::string_view method, const nlohmann::json& params, std::span<const HaylenBytes> buffers);

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace audio_player
