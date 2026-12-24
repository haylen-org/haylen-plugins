// The microphone of macOS: the input of AVAudioEngine as mono samples at the rate the app asks for, and the permission `microphone` of AVFoundation. The player runs without a bundle of its own, so macOS asks for the microphone in the name of the app that started it, such as the terminal. The frame thread is the main thread of AppKit, so the handlers and the answers of the prompt run there.

#import <AVFoundation/AVFoundation.h>

#include "MicrophoneDevice.hpp"

#include <string>
#include <string_view>
#include <utility>

// The recording of AVAudioEngine, whose input arrives as blocks of 32-bit floats on the thread of the audio system, which AVAudioConverter turns into mono samples at the rate of the stream before they enter it. A change of the input, such as a headset plugged in or out, stops the engine and sends the event `device-microphone.stopped`.
@interface MicrophoneRecording : NSObject

- (instancetype)initWithBridge:(const device_microphone_plugin::DeviceMicrophoneBridge&)bridge stream:(const std::string&)name sampleRate:(int)sampleRate failure:(std::string&)failure code:(std::string&)code;
- (void)stop;

@end

@implementation MicrophoneRecording {
    AVAudioEngine* engine;
    AVAudioConverter* converter;
    AVAudioPCMBuffer* converted;
    HaylenObject stream;
    id configurationChanges;
}

- (instancetype)initWithBridge:(const device_microphone_plugin::DeviceMicrophoneBridge&)bridge stream:(const std::string&)name sampleRate:(int)sampleRate failure:(std::string&)failure code:(std::string&)code {
    self = [super init];
    engine = [[AVAudioEngine alloc] init];
    AVAudioFormat* input = [engine.inputNode outputFormatForBus:0];
    if (input.sampleRate <= 0 || input.channelCount == 0) {
        failure = "This device has no microphone.";
        code = "unsupported";
        return nil;
    }

    AVAudioFormat* format = [[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32 sampleRate:sampleRate channels:1 interleaved:NO];
    converter = [[AVAudioConverter alloc] initFromFormat:input toFormat:format];
    converted = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:static_cast<AVAudioFrameCount>(sampleRate / 2)];
    stream = bridge.openStream(name, sampleRate);
    code = "microphoneFailed";
    if (converter == nil || converted == nil) {
        failure = "The microphone cannot record mono samples at " + std::to_string(sampleRate) + " Hz.";
        return nil;
    }
    if (stream.table == nullptr) {
        failure = "The audio stream \"" + name + "\" did not open.";
        return nil;
    }
    converter.downmix = YES;

    // The notification center keeps its block, so the block holds a copy of the bridge instead of the recording.
    __weak MicrophoneRecording* recording = self;
    const device_microphone_plugin::DeviceMicrophoneBridge events = bridge;
    [engine.inputNode installTapOnBus:0 bufferSize:1024 format:input block:^(AVAudioPCMBuffer* buffer, AVAudioTime*) { [recording push:buffer]; }];
    // clang-format off
    configurationChanges = [NSNotificationCenter.defaultCenter addObserverForName:AVAudioEngineConfigurationChangeNotification object:engine queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) {
        events.emit("device-microphone.stopped", {{"message", "The input of the microphone changed, such as a headset that was plugged in or out, which stopped the recording."}, {"code", "microphoneFailed"}});
    }];
    // clang-format on

    NSError* error = nil;
    if (![engine startAndReturnError:&error]) {
        [self stop];
        failure = "The microphone did not start: " + std::string(error.localizedDescription.UTF8String);
        return nil;
    }
    return self;
}

- (void)stop {
    [NSNotificationCenter.defaultCenter removeObserver:configurationChanges];
    [engine.inputNode removeTapOnBus:0];
    [engine stop];
}

// Hands the converter the one block of the tap, and pushes what it gives back.
- (void)push:(AVAudioPCMBuffer*)buffer {
    __block BOOL handed = NO;
    converted.frameLength = 0;
    // clang-format off
    AVAudioConverterOutputStatus status = [converter convertToBuffer:converted error:nil withInputFromBlock:^AVAudioBuffer*(AVAudioPacketCount, AVAudioConverterInputStatus* state) {
        if (handed) {
            *state = AVAudioConverterInputStatus_NoDataNow;
            return nil;
        }
        handed = YES;
        *state = AVAudioConverterInputStatus_HaveData;
        return buffer;
    }];
    // clang-format on
    if (status != AVAudioConverterOutputStatus_Error) {
        device_microphone_plugin::DeviceMicrophoneBridge::push(stream, converted.floatChannelData[0], converted.frameLength);
    }
}

@end

namespace device_microphone_plugin {

struct MicrophoneDevice::System : std::enable_shared_from_this<System> {
    explicit System(DeviceMicrophoneBridge value) : bridge(std::move(value)) {}

    DeviceMicrophoneBridge bridge;
    MicrophoneRecording* recording = nil;

    static std::string_view describe(AVAuthorizationStatus status) {
        switch (status) {
        case AVAuthorizationStatusNotDetermined:
            return "prompt";
        case AVAuthorizationStatusAuthorized:
            return "granted";
        case AVAuthorizationStatusDenied:
        case AVAuthorizationStatusRestricted:
            return "denied";
        }
        return "unknown";
    }

    void stopRecording() {
        [recording stop];
        recording = nil;
    }

    // Starts the recording once the process holds the microphone, after the prompt of the system where it does not hold it yet, and fails the call with the code `denied` otherwise.
    void start(std::uint64_t call, int sampleRate) {
        const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
        if (status == AVAuthorizationStatusAuthorized) {
            record(call, sampleRate);
            return;
        }
        if (status != AVAuthorizationStatusNotDetermined) {
            bridge.fail(call, DeviceMicrophoneBridge::kRefusal, "denied");
            return;
        }

        // The app may end while the person reads the prompt, which then answers nobody.
        const std::weak_ptr<System> waiting = weak_from_this();
        // clang-format off
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL allowed) {
            dispatch_async(dispatch_get_main_queue(), ^{
                const std::shared_ptr<System> recorder = waiting.lock();
                if (recorder == nullptr) {
                    return;
                }
                if (!allowed) {
                    recorder->bridge.fail(call, DeviceMicrophoneBridge::kRefusal, "denied");
                    return;
                }
                recorder->record(call, sampleRate);
            });
        }];
        // clang-format on
    }

    void record(std::uint64_t call, int sampleRate) {
        stopRecording();
        const std::string name = "microphone-" + std::to_string(sampleRate);
        std::string failure;
        std::string code;
        MicrophoneRecording* started = [[MicrophoneRecording alloc] initWithBridge:bridge stream:name sampleRate:sampleRate failure:failure code:code];
        if (started == nil) {
            bridge.fail(call, failure, code);
            return;
        }
        recording = started;
        bridge.succeed(call, {{"sampleRate", sampleRate}, {"channels", 1}, {"stream", name}});
    }
};

MicrophoneDevice::MicrophoneDevice(DeviceMicrophoneBridge bridge) : system(std::make_shared<System>(std::move(bridge))) {}

MicrophoneDevice::~MicrophoneDevice() {
    system->stopRecording();
}

void MicrophoneDevice::start(std::uint64_t call, int sampleRate) {
    system->start(call, sampleRate);
}

void MicrophoneDevice::stop(std::uint64_t call) {
    system->stopRecording();
    system->bridge.succeed(call, nullptr);
}

// Reads the state of the permission without asking, the state that macOS keeps for the app that started the player.
void MicrophoneDevice::permission(std::uint64_t call) {
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    system->bridge.succeed(call, System::describe(status));
}

void MicrophoneDevice::requestPermission(std::uint64_t call) {
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    if (status != AVAuthorizationStatusNotDetermined) {
        system->bridge.succeed(call, System::describe(status));
        return;
    }

    const DeviceMicrophoneBridge bridge = system->bridge;
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL allowed) { bridge.succeed(call, allowed ? "granted" : "denied"); }];
}

} // namespace device_microphone_plugin
