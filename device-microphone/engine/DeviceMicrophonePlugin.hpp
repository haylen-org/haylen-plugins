#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "DeviceMicrophoneBridge.hpp"
#include "MicrophoneDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace device_microphone_plugin {

// The desktop half of the Device Microphone plugin on macOS, Windows and Linux: it answers the methods of the plugin and pushes the mono samples of the microphone into an audio stream named after their rate. A recording ends with the engine that the plugin belongs to. Its handlers run on the frame thread and hand the work to `MicrophoneDevice`, which records through the API of each system and answers each call once, at once or later from any thread.
class DeviceMicrophonePlugin final {
  public:
    using Json = DeviceMicrophoneBridge::Json;

    static constexpr std::array<std::string_view, 5> kMethods{"device-microphone.reset", "device-microphone.start", "device-microphone.stop", "device-microphone.permission", "device-microphone.requestPermission"};

    explicit DeviceMicrophonePlugin(DeviceMicrophoneBridge value);
    DeviceMicrophonePlugin(const DeviceMicrophonePlugin&) = delete;
    DeviceMicrophonePlugin& operator=(const DeviceMicrophonePlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call) const;

  private:
    static constexpr int kDefaultRate = 48000;
    static constexpr int kMaxRate = 768000;

    // The rate of `start`, 48000 hertz when the parameters name none, or nothing for a rate that no microphone records at.
    [[nodiscard]] static std::optional<int> readSampleRate(const Json& params);

    DeviceMicrophoneBridge bridge;
    MicrophoneDevice device;
};

} // namespace device_microphone_plugin
