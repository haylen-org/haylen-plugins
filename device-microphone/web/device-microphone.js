// Web part of the Device Microphone plugin: `getUserMedia` through an audio worklet as mono samples at the rate the app asks for, into an audio stream named after its rate, and the permission `microphone`, which the browser offers only to secure pages. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin.
import Permissions from "haylen-plugin:system-permissions";

export default class DeviceMicrophonePlugin {
    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The page asks for the microphone by opening it, and closes it at once.
    static async requestMicrophone() {
        try {
            const media = await navigator.mediaDevices.getUserMedia({ audio: true });
            media.getTracks().forEach((track) => track.stop());
            return "granted";
        } catch (error) {
            if (error.name === "NotAllowedError") {
                return "denied";
            }
            if (error.name === "NotFoundError" || error.name === "OverconstrainedError") {
                return { state: "unsupported", message: "This device has no microphone." };
            }
            return "unknown";
        }
    }

    start(context) {
        this.context = context;
        this.recording = null;
        // Counts the starts, the stops and the ends of apps, so a start that awaits the permission or the microphone learns that a later call took its place.
        this.requests = 0;

        Permissions.add(context, {
            name: "microphone",
            capability: "the microphone",
            needs: { secureContext: true, api: "navigator.mediaDevices.getUserMedia", permissionsPolicy: "microphone" },
            query: "microphone",
            request: DeviceMicrophonePlugin.requestMicrophone,
        });

        // The recording ends with the app that started it, while the plugin lives as long as the page.
        context.on("appStopping", () => this.stop());

        context.addHandler("start", (params) => this.startRecording(params));

        context.addHandler("stop", () => {
            this.stop();
            return null;
        });
    }

    // The page stops the plugin when the runtime ends or the page unloads for good, so the microphone and its audio context close.
    stop() {
        this.requests += 1;
        this.stopRecording();
    }

    // Fails a start that a later call replaced, and lets go of the microphone that it opened already.
    requireCurrent(request, media, audio) {
        if (request === this.requests) {
            return;
        }
        media?.getTracks().forEach((track) => track.stop());
        audio?.close();
        throw DeviceMicrophonePlugin.failure("The microphone stopped or started again before this start ended.", "cancelled");
    }

    stopRecording() {
        if (!this.recording) {
            return;
        }
        this.recording.media.getTracks().forEach((track) => track.stop());
        this.recording.audio.close();
        this.recording = null;
    }

    // The audio context records at the rate of the stream, which the browser converts the input of the device to.
    async startRecording(params) {
        const context = this.context;
        context.require({ api: "AudioWorkletNode" });
        this.requests += 1;
        const request = this.requests;
        await Permissions.require(context, "microphone");
        this.requireCurrent(request);
        this.stopRecording();

        let media;
        try {
            media = await navigator.mediaDevices.getUserMedia({ audio: { channelCount: 1, echoCancellation: false, noiseSuppression: false, autoGainControl: false } });
        } catch (error) {
            if (error.name === "NotFoundError" || error.name === "OverconstrainedError") {
                throw DeviceMicrophonePlugin.failure("This device has no microphone.", "unsupported");
            }
            throw DeviceMicrophonePlugin.failure(`The microphone did not start: ${error.message}`, "microphoneFailed");
        }

        this.requireCurrent(request, media);

        const audio = new AudioContext({ sampleRate: params.sampleRate });
        await audio.audioWorklet.addModule(new URL("./microphone-worklet.js", import.meta.url));
        this.requireCurrent(request, media, audio);
        const name = `microphone-${params.sampleRate}`;
        const stream = context.openAudioStream(name, { sampleRate: params.sampleRate, channels: 1 });
        const node = new AudioWorkletNode(audio, "microphone-recording");
        node.port.onmessage = (event) => stream.push(event.data);
        audio.createMediaStreamSource(media).connect(node);
        // A browser starts an audio context only after a gesture of the person, such as the tap that started the recording, and keeps it suspended until then.
        audio.resume();

        const running = { media, audio };
        media.getAudioTracks()[0].addEventListener("ended", () => {
            if (this.recording === running) {
                this.stopRecording();
                context.emit("stopped", { message: "The microphone went away, such as when the person unplugged it or turned it off in the browser.", code: "microphoneFailed" });
            }
        });
        this.recording = running;
        return { sampleRate: params.sampleRate, channels: 1, stream: name };
    }
}
