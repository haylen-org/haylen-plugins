#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "DeviceCameraBridge.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#if defined(__APPLE__)
#include "MacosCamera.hpp"
#elif defined(_WIN32)
#include "WindowsCamera.hpp"
#else
#include "LinuxCamera.hpp"
#endif

namespace device_camera_plugin {

// The desktop half of the Device Camera plugin on macOS, Windows and Linux: the cameras of the system into the video stream `camera`, photos as JPEG bytes and the handlers of the permission `camera`, which the camera of each system serves. The handlers run on the frame thread, and the camera answers and pushes frames from any thread, until it ends with the engine that the plugin belongs to.
class DeviceCameraPlugin final {
  public:
    static constexpr std::array<std::string_view, 7> kMethods{"device-camera.reset", "device-camera.cameras", "device-camera.start", "device-camera.stop", "device-camera.takePhoto", "device-camera.permission", "device-camera.requestPermission"};

    explicit DeviceCameraPlugin(DeviceCameraBridge value);
    DeviceCameraPlugin(const DeviceCameraPlugin&) = delete;
    DeviceCameraPlugin& operator=(const DeviceCameraPlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call) const;

  private:
#if defined(__APPLE__)
    using Camera = MacosCamera;
#elif defined(_WIN32)
    using Camera = WindowsCamera;
#else
    using Camera = LinuxCamera;
#endif

    void start(const HaylenPlatformNativeCallsCall& call);

    DeviceCameraBridge bridge;
    Camera camera;
};

} // namespace device_camera_plugin
