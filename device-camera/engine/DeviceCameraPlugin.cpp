#include "DeviceCameraPlugin.hpp"

#include <utility>

namespace device_camera_plugin {

DeviceCameraPlugin::DeviceCameraPlugin(DeviceCameraBridge value) : bridge(std::move(value)), camera(bridge) {}

// The Lua API sends `device-camera.reset` as it loads, which finds no capture here, since the one of an earlier app ended with its engine.
void DeviceCameraPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method(call.method.data, call.method.size);
    if (method == "device-camera.reset" || method == "device-camera.stop") {
        camera.stop(call.id);
    } else if (method == "device-camera.cameras") {
        camera.cameras(call.id);
    } else if (method == "device-camera.start") {
        start(call);
    } else if (method == "device-camera.takePhoto") {
        camera.takePhoto(call.id);
    } else if (method == "device-camera.permission") {
        camera.permission(call.id);
    } else {
        camera.requestPermission(call.id);
    }
}

void DeviceCameraPlugin::start(const HaylenPlatformNativeCallsCall& call) {
    if (!bridge.hasStreams()) {
        bridge.fail(call.id, "An embedded app starts no camera, since its frames go through the video stream that only the app of the window has.", "unsupported");
        return;
    }
    camera.start(call.id, DeviceCameraBridge::Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false));
}

// Every call of the camera answers within moments, so a call that the app gave up has nothing to stop.
void DeviceCameraPlugin::cancel(std::uint64_t) const {}

} // namespace device_camera_plugin
