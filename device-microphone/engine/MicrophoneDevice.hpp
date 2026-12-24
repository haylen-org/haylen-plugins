#pragma once

#include <cstdint>
#include <memory>

#include "DeviceMicrophoneBridge.hpp"

namespace device_microphone_plugin {

// The microphone of the system, which the file of each system implements: `MicrophoneDevice.mm` with AVAudioEngine on macOS, `MicrophoneDeviceWindows.cpp` with WASAPI and `MicrophoneDeviceLinux.cpp` with ALSA. Its methods run on the frame thread and answer each call once through the bridge. A recording pushes mono floats into the audio stream `microphone-<rate>` and stops with the event `device-microphone.stopped` when the input goes away. The end of the device stops the recording and joins its threads.
class MicrophoneDevice final {
  public:
    explicit MicrophoneDevice(DeviceMicrophoneBridge bridge);
    ~MicrophoneDevice();
    MicrophoneDevice(const MicrophoneDevice&) = delete;
    MicrophoneDevice& operator=(const MicrophoneDevice&) = delete;

    // Stops a recording that runs and starts one at the rate, once the permission `microphone` allows it.
    void start(std::uint64_t call, int sampleRate);
    void stop(std::uint64_t call);
    void permission(std::uint64_t call);
    void requestPermission(std::uint64_t call);

  private:
    // The recording and the threads of the system, which the file of each system defines.
    struct System;

    std::shared_ptr<System> system;
};

} // namespace device_microphone_plugin
