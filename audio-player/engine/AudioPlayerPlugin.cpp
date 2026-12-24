#include "AudioPlayerPlugin.hpp"

#include <span>
#include <utility>

#include "AudioPlayerFailure.hpp"
#include "AudioPlayerProcess.hpp"

namespace audio_player_plugin {

AudioPlayerPlugin::AudioPlayerPlugin(AudioPlayerBridge value, HaylenObject kept) : bridge(std::move(value)), keptPlayer(kept) {
    if (keptPlayer.table != nullptr) {
        player.reset(static_cast<const AudioPlayerProcess::KeptPlayerTable*>(keptPlayer.table)->take(keptPlayer.self));
    }

    if (player) {
        player->setBridge(bridge);
        return;
    }
    player = std::make_unique<SystemPlayer>(bridge);
}

AudioPlayerPlugin::~AudioPlayerPlugin() {
    if (keptPlayer.table != nullptr && player->outlivesApp()) {
        static_cast<const AudioPlayerProcess::KeptPlayerTable*>(keptPlayer.table)->keep(keptPlayer.self, player.release());
    }
}

// The engine hands JSON text, which the plugin reads without exceptions, and a refused call answers with its sentence and code.
void AudioPlayerPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const nlohmann::json params = nlohmann::json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);

    try {
        bridge.succeed(call.id, player->handle(method, params.is_object() ? params : nlohmann::json::object(), std::span(call.buffers, call.buffersCount)));
    } catch (const AudioPlayerFailure& failure) {
        bridge.fail(call.id, failure.what(), failure.getCode());
    }
}

void AudioPlayerPlugin::cancel(std::uint64_t) const {}

} // namespace audio_player_plugin
