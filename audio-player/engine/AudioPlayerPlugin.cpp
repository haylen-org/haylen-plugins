#include "AudioPlayerPlugin.hpp"

#include <utility>

#include "AudioPlayerFailure.hpp"

namespace audio_player {

AudioPlayerPlugin::AudioPlayerPlugin(AudioPlayerBridge value) : bridge(std::move(value)), player(*this) {}

// The engine hands JSON text, which the plugin reads without exceptions, and a refused call answers with its sentence and code.
void AudioPlayerPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const Json params = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);

    try {
        const Json result = player.handle(method, params.is_object() ? params : Json::object(), std::span(call.buffers, call.buffersCount));
        bridge.resolve(call.id, true, write(result));
    } catch (const AudioPlayerFailure& failure) {
        bridge.resolve(call.id, false, write({{"message", failure.what()}, {"code", failure.getCode()}}));
    }
}

void AudioPlayerPlugin::cancel(std::uint64_t) const {}

void AudioPlayerPlugin::emit(std::string_view event, const Json& payload) const {
    const std::string name = "audio-player." + std::string(event);
    bridge.emit(name, write(payload));
}

std::vector<std::byte> AudioPlayerPlugin::readBytes(const Json& value, std::span<const HaylenBytes> buffers) {
    const auto index = value.is_object() ? value.find("$bytes") : value.end();
    if (index == value.end() || !index->is_number_unsigned() || index->get<std::size_t>() >= buffers.size()) {
        return {};
    }

    const HaylenBytes& buffer = buffers[index->get<std::size_t>()];
    const auto* bytes = static_cast<const std::byte*>(buffer.data);
    return {bytes, bytes + buffer.size};
}

std::string AudioPlayerPlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

} // namespace audio_player
