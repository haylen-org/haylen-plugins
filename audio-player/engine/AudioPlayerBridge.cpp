#include "AudioPlayerBridge.hpp"

#include <string>
#include <utility>

#include "haylen/contract/c/HaylenPlatform.h"

namespace audio_player_plugin {

AudioPlayerBridge::AudioPlayerBridge(std::shared_ptr<AudioPlayerReplies> engine) : replies(std::move(engine)) {}

void AudioPlayerBridge::succeed(std::uint64_t call, const nlohmann::json& value) const {
    resolve(call, true, value);
}

void AudioPlayerBridge::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    resolve(call, false, {{"message", message}, {"code", code}});
}

void AudioPlayerBridge::emit(std::string_view event, const nlohmann::json& payload) const {
    const std::string name = "audio-player." + std::string(event);
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = {name.data(), name.size()};
    sent.payload = {json.data(), json.size()};
    replies->emit(sent);
}

std::vector<std::byte> AudioPlayerBridge::readBytes(const nlohmann::json& value, std::span<const HaylenBytes> buffers) {
    const auto index = value.is_object() ? value.find("$bytes") : value.end();
    if (index == value.end() || !index->is_number_unsigned() || index->get<std::size_t>() >= buffers.size()) {
        return {};
    }

    const HaylenBytes& buffer = buffers[index->get<std::size_t>()];
    const auto* bytes = static_cast<const std::byte*>(buffer.data);
    return {bytes, bytes + buffer.size};
}

void AudioPlayerBridge::resolve(std::uint64_t call, bool ok, const nlohmann::json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = {json.data(), json.size()};
    replies->resolve(reply);
}

std::string AudioPlayerBridge::write(const nlohmann::json& value) {
    return value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

} // namespace audio_player_plugin
