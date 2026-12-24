#include "AudioPlayerProcess.hpp"

#include "haylen/contract/c/HaylenContractVersion.h"

// The entry of the process part, which the generated project of the app lists next to the entry of the engine part and the players find in the same library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_audio_player_process(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return audio_player_plugin::AudioPlayerProcess::define(definition);
}

namespace audio_player_plugin {

const AudioPlayerProcess::KeptPlayerTable AudioPlayerProcess::kKeptPlayerTable{&AudioPlayerProcess::keep, &AudioPlayerProcess::take};

HaylenResult AudioPlayerProcess::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<AudioPlayerProcess>();
    part->provisions[0].service = text(kKeptPlayer);
    part->provisions[0].object = {&kKeptPlayerTable, part.get()};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = text("audio-player");
    definition->name = text("Audio Player");
    definition->version = text("1.0.0");
    definition->provisions = part->provisions.data();
    definition->provisionCount = part->provisions.size();
    definition->stopProcess = &AudioPlayerProcess::stopProcess;
    definition->release = &AudioPlayerProcess::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString AudioPlayerProcess::text(std::string_view value) {
    return {value.data(), value.size()};
}

void AudioPlayerProcess::stopProcess(void* self) {
    static_cast<AudioPlayerProcess*>(self)->player.reset();
}

void AudioPlayerProcess::release(void* self) {
    const std::unique_ptr<AudioPlayerProcess> part(static_cast<AudioPlayerProcess*>(self));
}

void AudioPlayerProcess::keep(void* self, SystemPlayer* player) {
    static_cast<AudioPlayerProcess*>(self)->player.reset(player);
}

SystemPlayer* AudioPlayerProcess::take(void* self) {
    return static_cast<AudioPlayerProcess*>(self)->player.release();
}

} // namespace audio_player_plugin
