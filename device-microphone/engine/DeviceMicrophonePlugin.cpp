#include "DeviceMicrophonePlugin.hpp"

#include <utility>

namespace device_microphone_plugin {

DeviceMicrophonePlugin::DeviceMicrophonePlugin(DeviceMicrophoneBridge value) : bridge(std::move(value)), device(bridge) {}

// The Lua API of every app sends `device-microphone.reset` as it loads, which finds no recording here, since the one of an earlier app ended with its engine.
void DeviceMicrophonePlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method(call.method.data, call.method.size);
    if (method == "device-microphone.reset" || method == "device-microphone.stop") {
        device.stop(call.id);
        return;
    }
    if (method == "device-microphone.permission") {
        device.permission(call.id);
        return;
    }
    if (method == "device-microphone.requestPermission") {
        device.requestPermission(call.id);
        return;
    }

    if (!bridge.hasStreams()) {
        bridge.fail(call.id, "An embedded app records no microphone, since its samples go through the audio streams that only the app of the window has.", "unsupported");
        return;
    }
    const Json params = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const std::optional<int> sampleRate = readSampleRate(params);
    if (!sampleRate) {
        bridge.fail(call.id, "The sample rate of the microphone is a positive number of hertz.", "microphoneFailed");
        return;
    }
    device.start(call.id, *sampleRate);
}

// A start answers once the system opened the microphone, which nothing can stop halfway, so a call that the app gave up has nothing to end.
void DeviceMicrophonePlugin::cancel(std::uint64_t) const {}

std::optional<int> DeviceMicrophonePlugin::readSampleRate(const Json& params) {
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

} // namespace device_microphone_plugin
