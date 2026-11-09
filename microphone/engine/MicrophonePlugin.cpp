#include "MicrophonePlugin.hpp"

namespace microphone {

MicrophonePlugin::MicrophonePlugin(const Services& value) : services(value), device(*this) {}

// The Lua API of every app sends `microphone.reset` as it loads, so a recording that an earlier app of the process left running stops.
void MicrophonePlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method(call.method.data, call.method.size);
    if (method == "microphone.reset" || method == "microphone.stop") {
        device.stop(call.id);
        return;
    }
    if (method == "microphone.permission") {
        device.permission(call.id);
        return;
    }
    if (method == "microphone.requestPermission") {
        device.requestPermission(call.id);
        return;
    }

    const Json params = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const std::optional<int> sampleRate = readSampleRate(params);
    if (!sampleRate) {
        fail(call.id, "The sample rate of the microphone is a positive number of hertz.", "microphoneFailed");
        return;
    }
    device.start(call.id, *sampleRate);
}

// A start answers once the system opened the microphone, which nothing can stop halfway, so a call that the app gave up has nothing to end.
void MicrophonePlugin::cancel(std::uint64_t) const {}

void MicrophonePlugin::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, result);
}

void MicrophonePlugin::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    resolve(call, false, {{"message", message}, {"code", code}});
}

void MicrophonePlugin::emit(std::string_view event, const Json& payload) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

HaylenObject MicrophonePlugin::openStream(std::string_view name, int sampleRate) const {
    HaylenPlatformStreamsAudioOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_AUDIO_OPTIONS_TYPE;
    options.plugin = text("microphone");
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

void MicrophonePlugin::push(HaylenObject stream, const void* samples, std::size_t frames) {
    std::uint64_t written = 0;
    static_cast<const HaylenPlatformAudioStreamTable*>(stream.table)->push(stream.self, {samples, frames * sizeof(float)}, &written, nullptr);
}

std::optional<int> MicrophonePlugin::readSampleRate(const Json& params) {
    if (!params.is_object()) {
        return kDefaultRate;
    }
    const auto found = params.find("sampleRate");
    if (found == params.end() || !found->is_number()) {
        return kDefaultRate;
    }

    const double rate = found->get<double>();
    if (rate < 1 || rate > kMaxRate) {
        return std::nullopt;
    }
    return static_cast<int>(rate);
}

std::string MicrophonePlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString MicrophonePlugin::text(std::string_view value) {
    return {value.data(), value.size()};
}

void MicrophonePlugin::resolve(std::uint64_t call, bool ok, const Json& value) const {
    const std::string json = write(value);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

} // namespace microphone
