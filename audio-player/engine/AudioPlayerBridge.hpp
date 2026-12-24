#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "AudioPlayerReplies.hpp"
#include "haylen/contract/HaylenContract.h"

namespace audio_player_plugin {

// The answers and the events of the plugin for its engine, from any thread. Every copy speaks to the same engine, so the player of the system holds one of its own.
class AudioPlayerBridge final {
  public:
    explicit AudioPlayerBridge(std::shared_ptr<AudioPlayerReplies> engine);

    void succeed(std::uint64_t call, const nlohmann::json& value) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;

    // Sends the event `audio-player.<event>` to the app.
    void emit(std::string_view event, const nlohmann::json& payload) const;

    // The bytes of the buffer of the call that `{"$bytes": N}` names, or none for any other value.
    [[nodiscard]] static std::vector<std::byte> readBytes(const nlohmann::json& value, std::span<const HaylenBytes> buffers);

  private:
    void resolve(std::uint64_t call, bool ok, const nlohmann::json& value) const;
    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const nlohmann::json& value);

    std::shared_ptr<AudioPlayerReplies> replies;
};

} // namespace audio_player_plugin
