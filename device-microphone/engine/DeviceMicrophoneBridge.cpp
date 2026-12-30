#include "DeviceMicrophoneBridge.hpp"

#include <utility>

namespace device_microphone_plugin {

DeviceMicrophoneBridge::DeviceMicrophoneBridge(std::shared_ptr<DeviceMicrophoneReplies> engine, const Services& value) : replies(std::move(engine)), services(value) {}

void DeviceMicrophoneBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result);
}

void DeviceMicrophoneBridge::fail(std::uint64_t call, std::string_view message, std::string_view code, const Json& data) const {
    Json failure{{"message", message}, {"code", code}};
    if (!data.is_null()) {
        failure["data"] = data;
    }

    resolve(call, false, failure);
}

void DeviceMicrophoneBridge::emit(std::string_view event, const Json& payload) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    replies->emit(sent);
}

bool DeviceMicrophoneBridge::hasStreams() const {
    return services.streams.table != nullptr;
}

HaylenObject DeviceMicrophoneBridge::openStream(std::string_view name, int sampleRate) const {
    HaylenPlatformStreamsAudioOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
    options.plugin = text("device-microphone");
    options.name = text(name);
    options.sampleRate = static_cast<std::uint32_t>(sampleRate);
    options.channels = 1;
    options.format = HAYLEN_PLATFORM_STREAMS_SAMPLE_FORMAT_FLOAT32;
    options.capacity = static_cast<std::uint32_t>(sampleRate);

    HaylenObject stream{};
    if (static_cast<const HaylenPlatformStreamsTable*>(services.streams.table)->openAudio(services.streams.self, &options, &stream, nullptr) != HAYLEN_RESULT_OK) {
        return {};
    }
    return stream;
}

void DeviceMicrophoneBridge::push(HaylenObject stream, const void* samples, std::size_t frames) {
    std::uint64_t written = 0;
    static_cast<const HaylenPlatformAudioStreamTable*>(stream.table)->push(stream.self, {samples, frames * sizeof(float)}, &written, nullptr);
}

std::string DeviceMicrophoneBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString DeviceMicrophoneBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

void DeviceMicrophoneBridge::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

} // namespace device_microphone_plugin
