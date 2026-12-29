#include "MacosCamera.hpp"

#import <AVFoundation/AVFoundation.h>

#include <span>
#include <string>

#import "MacosCameraDevices.h"
#import "MacosCapture.h"

namespace device_camera_plugin {

struct MacosCamera::Session {
    MacosCapture* capture = nil;
};

MacosCamera::MacosCamera(const DeviceCameraBridge& owner) : bridge(owner), session(std::make_shared<Session>()) {}

MacosCamera::~MacosCamera() {
    stopCapture();
}

void MacosCamera::cameras(std::uint64_t call) {
    require(call, [this, call] { listCameras(call); });
}

void MacosCamera::start(std::uint64_t call, const nlohmann::json& params) {
    require(call, [this, call, params] { open(call, params); });
}

void MacosCamera::stop(std::uint64_t call) {
    stopCapture();
    bridge.succeed(call, nullptr);
}

void MacosCamera::takePhoto(std::uint64_t call) {
    MacosCapture* capture = session->capture;
    if (capture == nil) {
        bridge.fail(call, "The camera is off. Call \"deviceCamera.startAsync\" first.", "cameraOff");
        return;
    }
    if (![capture hasFrame]) {
        bridge.fail(call, "The camera has no frame yet.", "noFrame");
        return;
    }

    int width = 0;
    int height = 0;
    NSData* jpeg = [capture photoWidth:&width height:&height];
    if (jpeg == nil) {
        bridge.fail(call, "The frame of the camera did not encode as a JPEG file.", "cameraFailed");
        return;
    }
    const HaylenBytes buffer{.data = jpeg.bytes, .size = jpeg.length};
    bridge.succeed(call, {{"jpeg", {{"$bytes", 0}}}, {"width", width}, {"height", height}}, std::span(&buffer, 1));
}

// Reads the state of the permission `camera` without asking, the state that macOS keeps for the app that started the player.
void MacosCamera::permission(std::uint64_t call) const {
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    bridge.succeed(call, [MacosCameraDevices stateOf:status]);
}

void MacosCamera::requestPermission(std::uint64_t call) const {
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    if (status != AVAuthorizationStatusNotDetermined) {
        bridge.succeed(call, [MacosCameraDevices stateOf:status]);
        return;
    }
    const DeviceCameraBridge answering = bridge;
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL allowed) { answering.succeed(call, allowed ? "granted" : "denied"); }];
}

void MacosCamera::require(std::uint64_t call, std::function<void()> granted) const {
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    if (status == AVAuthorizationStatusAuthorized) {
        granted();
        return;
    }
    if (status != AVAuthorizationStatusNotDetermined) {
        bridge.fail(call, DeviceCameraBridge::kRefusal, "denied");
        return;
    }

    // The app may end while the person reads the prompt, which then answers nobody.
    const DeviceCameraBridge refusing = bridge;
    const std::weak_ptr<Session> waiting = session;
    // clang-format off
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL allowed) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (waiting.expired()) {
                return;
            }
            if (!allowed) {
                refusing.fail(call, DeviceCameraBridge::kRefusal, "denied");
                return;
            }
            granted();
        });
    }];
    // clang-format on
}

void MacosCamera::listCameras(std::uint64_t call) const {
    nlohmann::json cameras = nlohmann::json::array();
    for (AVCaptureDevice* device in [MacosCameraDevices devices]) {
        cameras.push_back([MacosCameraDevices describe:device]);
    }
    bridge.succeed(call, cameras);
}

void MacosCamera::open(std::uint64_t call, const nlohmann::json& params) {
    std::string failure;
    AVCaptureDevice* device = [MacosCameraDevices find:params failure:&failure];
    if (device == nil) {
        bridge.fail(call, failure, "noCamera");
        return;
    }

    stopCapture();
    std::string error;
    const int width = DeviceCameraBridge::readSize(params, "width", 0);
    const int height = DeviceCameraBridge::readSize(params, "height", 0);
    MacosCapture* capture = [[MacosCapture alloc] initWithDevice:device width:width height:height bridge:bridge error:&error];
    if (capture == nil) {
        bridge.fail(call, error, "cameraFailed");
        return;
    }
    session->capture = capture;

    nlohmann::json started = [MacosCameraDevices describe:device];
    started["width"] = capture.width;
    started["height"] = capture.height;
    bridge.succeed(call, started);
}

void MacosCamera::stopCapture() {
    [session->capture stop];
    session->capture = nil;
}

} // namespace device_camera_plugin
