import AVFoundation
import Foundation

// Native part of the Device Microphone plugin on Apple platforms: the input of AVAudioEngine as mono samples at the rate the app asks for, into an audio stream named after its rate, and the permission `microphone`. Apple TV takes a microphone from tvOS 17 on, the one of an iPhone or an iPad that the person connects in the picker of the Continuity Camera.
@objc(DeviceMicrophonePlugin)
final class DeviceMicrophonePlugin: NSObject, HaylenPlugin {
    struct Empty: Codable {}

    struct Start: Decodable {
        let sampleRate: Int
    }

    struct Started: Encodable {
        let sampleRate: Int
        let channels: Int
        let stream: String
    }

    struct Stopped: Encodable {
        let message: String
        let code: String
    }

    // Counts the starts, the stops and the ends of apps, so a start that awaits the permission or a device learns that a later call took its place.
    private var request = 0

    // The recording of AVAudioEngine exists on Apple TV from tvOS 17 on, so the plugin keeps it as an object and reads it back through `recording`.
    private var recordingObject: AnyObject?

    @available(tvOS 17.0, *)
    private var recording: MicrophoneRecording? {
        get { recordingObject as? MicrophoneRecording }
        set { recordingObject = newValue }
    }

    func start(with context: HaylenPluginContext) {
        Permissions.add(MicrophonePermission.make(), on: context)

        // The recording ends with the app that started it, while the plugin lives as long as the process.
        context.on("appStopping") { [unowned self] _ in
            self.request += 1
            self.stopRecording()
        }

        context.addHandler("start") { [unowned self] (params: Start) async throws -> Started in
            guard #available(tvOS 17.0, *) else {
                throw MicrophonePermission.unavailable
            }
            self.request += 1
            let request = self.request
            try await Permissions.require("microphone", on: context)
            #if os(tvOS)
            try await MicrophoneContinuityPicker.connect(context)
            #endif
            guard request == self.request else {
                throw HaylenFailure("The microphone stopped or started again before this start ended.", code: "cancelled")
            }

            self.stopRecording()
            let name = "microphone-\(params.sampleRate)"
            let recording = try MicrophoneRecording(context: context, stream: name, sampleRate: params.sampleRate) { message in
                try? context.emit("stopped", Stopped(message: message, code: "microphoneFailed"))
            }
            self.recording = recording
            return Started(sampleRate: params.sampleRate, channels: 1, stream: name)
        }

        context.addHandler("stop") { [unowned self] (_: Empty) async throws -> Empty? in
            self.request += 1
            self.stopRecording()
            return nil
        }
    }

    private func stopRecording() {
        guard #available(tvOS 17.0, *) else {
            return
        }
        recording?.stop()
        recording = nil
    }
}
