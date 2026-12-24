#include "ArKitAccess.hpp"

#import <ARKit/ARKit.h>
#import <AVFoundation/AVFoundation.h>

namespace augmented_reality_plugin {

ArKitAccess::ArKitAccess(bool asking) : asks(asking) {
    if (!asks || read().state != State::Prompt) {
        return;
    }

    // The status of the system changes before the handler runs, and the session reads it in its next frame.
    // clang-format off
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL) {}];
    // clang-format on
}

ArInquiry::Answer ArKitAccess::poll() {
    const Answer answer = read();
    return asks && answer.state == State::Prompt ? Answer{} : answer;
}

// The system ends an app that asks for the camera without saying why in its `Info.plist`, so the key is checked first.
ArInquiry::Answer ArKitAccess::read() {
    if (!ARWorldTrackingConfiguration.isSupported) {
        return {.state = State::Unsupported, .message = "This device runs no augmented reality, which ARKit offers on an iPhone or an iPad and not in the simulator."};
    }

    if ([NSBundle.mainBundle objectForInfoDictionaryKey:@"NSCameraUsageDescription"] == nil) {
        return {.state = State::Unsupported, .message = "The app does not say why it uses the camera. Give the plugin \"camera\" a text in its parameter \"cameraUsage\" in \"haylen.json\", which writes the key \"NSCameraUsageDescription\" of the \"Info.plist\"."};
    }

    switch ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo]) {
    case AVAuthorizationStatusAuthorized:
        return {.state = State::Granted, .message = {}};
    case AVAuthorizationStatusNotDetermined:
        return {.state = State::Prompt, .message = {}};
    case AVAuthorizationStatusRestricted:
        return {.state = State::Denied, .message = "The settings of this device keep the camera from the app, such as the ones of a parent or a company."};
    case AVAuthorizationStatusDenied:
        return {.state = State::Denied, .message = "The person keeps the camera from the app. They let the app use it in the Settings app of the device, in the page of the app."};
    }
}

} // namespace augmented_reality_plugin
