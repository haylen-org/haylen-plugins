#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

#if defined(__APPLE__)
#include "MacosCamera.hpp"
#elif defined(_WIN32)
#include "WindowsCamera.hpp"
#else
#include "LinuxCamera.hpp"
#endif

namespace device_camera {

// The desktop half of the Device Camera plugin on macOS, Windows and Linux: the cameras of the system into the video stream `camera`, photos as JPEG bytes and the handlers of the permission `camera`, which the camera of each system serves. The handlers run on the frame thread, and the plugin answers and pushes frames from any thread through the services of the process, which outlive every engine.
class DeviceCameraPlugin final {
  public:
    using Json = nlohmann::json;

    // The services of the process that the engine part hands the plugin once.
    struct Services {
        HaylenObject replies{};
        HaylenObject streams{};
    };

    static constexpr std::array<std::string_view, 7> kMethods{"device-camera.reset", "device-camera.cameras", "device-camera.start", "device-camera.stop", "device-camera.takePhoto", "device-camera.permission", "device-camera.requestPermission"};
    static constexpr std::string_view kRefusal = "The person has not allowed the camera. Ask for it with \"deviceCamera.requestPermission('camera')\", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.";

    // The plugin lives as long as the process, so a capture that an earlier app of the process left running stays until the Lua API of the next app resets it.
    explicit DeviceCameraPlugin(const Services& value);
    DeviceCameraPlugin(const DeviceCameraPlugin&) = delete;
    DeviceCameraPlugin& operator=(const DeviceCameraPlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call) const;

    void succeed(std::uint64_t call, const Json& result, std::span<const HaylenBytes> buffers = {}) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;

    // Sends the event `device-camera.stopped` with the code `cameraFailed` for a camera that stopped by itself while it ran.
    void emitStopped(std::string_view message) const;

    // Opens the video stream `camera` in the pixel format of the camera of the system, which the process keeps, or returns an object without a table when it does not open.
    [[nodiscard]] HaylenObject openStream(HaylenPlatformStreamsPixelFormat format) const;
    // Copies a frame into the stream from any thread.
    static void push(HaylenObject stream, const void* pixels, int width, int height, int stride, double timestamp);

    // The fields `id`, `name` and `facing` that the list of the cameras and the answer of a start share.
    [[nodiscard]] static Json describe(std::string_view id, std::string_view name, std::string_view facing);

    [[nodiscard]] static std::optional<std::string> readText(const Json& params, const char* key);
    [[nodiscard]] static int readSize(const Json& params, const char* key, int fallback);

  private:
#if defined(__APPLE__)
    using Camera = MacosCamera;
#elif defined(_WIN32)
    using Camera = WindowsCamera;
#else
    using Camera = LinuxCamera;
#endif

    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    Services services;
    Camera camera;
};

} // namespace device_camera
