#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "MicrophoneDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace device_microphone {

// The desktop half of the Device Microphone plugin on macOS, Windows and Linux: it answers the methods of the plugin and pushes the mono samples of the microphone into an audio stream named after their rate, through the services of the process, which outlive every engine. Its handlers run on the frame thread and hand the work to `MicrophoneDevice`, which records through the API of each system and answers each call once, at once or later from any thread.
class DeviceMicrophonePlugin final {
  public:
    using Json = nlohmann::json;

    // The services of the process that the engine part hands the plugin once.
    struct Services {
        HaylenObject replies{};
        HaylenObject streams{};
    };

    static constexpr std::array<std::string_view, 5> kMethods{"device-microphone.reset", "device-microphone.start", "device-microphone.stop", "device-microphone.permission", "device-microphone.requestPermission"};
    // The failure of a use of the microphone that the person or the system refused.
    static constexpr std::string_view kRefusal = "The person has not allowed the microphone. Ask for it with \"deviceMicrophone.requestPermission('microphone')\", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.";

    // The plugin lives as long as the process, so a recording that an earlier app of the process left running stays until the next app sends `device-microphone.reset`.
    explicit DeviceMicrophonePlugin(const Services& value);
    DeviceMicrophonePlugin(const DeviceMicrophonePlugin&) = delete;
    DeviceMicrophonePlugin& operator=(const DeviceMicrophonePlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call) const;

    void succeed(std::uint64_t call, const Json& result) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    void emit(std::string_view event, const Json& payload) const;

    // Opens the audio stream of mono floats with the name and the rate, whose ring holds one second, or returns an object without a table when it does not open.
    [[nodiscard]] HaylenObject openStream(std::string_view name, int sampleRate) const;
    // Writes frames of mono floats into the stream from the one thread that records.
    static void push(HaylenObject stream, const void* samples, std::size_t frames);

  private:
    static constexpr int kDefaultRate = 48000;
    static constexpr int kMaxRate = 768000;

    // The rate of `start`, 48000 hertz when the parameters name none, or nothing for a rate that no microphone records at.
    [[nodiscard]] static std::optional<int> readSampleRate(const Json& params);
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    void resolve(std::uint64_t call, bool ok, const Json& value) const;

    Services services;
    MicrophoneDevice device;
};

} // namespace device_microphone
