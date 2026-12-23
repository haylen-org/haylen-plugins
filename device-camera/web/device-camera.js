// Web part of the Device Camera plugin: `getUserMedia` into the video stream `camera`, photos as JPEG bytes and the permission `camera`, which the browser offers only to secure pages. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin.
import Permissions from "haylen-plugin:system-permissions";

export default class DeviceCameraPlugin {
    static kFacingModes = { front: "user", back: "environment" };

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The page asks for the camera by opening it, and closes it at once.
    static async requestCamera() {
        try {
            const media = await navigator.mediaDevices.getUserMedia({ video: true });
            media.getTracks().forEach((track) => track.stop());
            return "granted";
        } catch (error) {
            if (error.name === "NotAllowedError") {
                return "denied";
            }
            if (error.name === "NotFoundError" || error.name === "OverconstrainedError") {
                return { state: "unsupported", message: "This device has no camera." };
            }
            return "unknown";
        }
    }

    // Browsers tell the way a camera faces through the capabilities of its device where they know it, and a camera that faces neither way counts as external.
    static facingOf(device) {
        const modes = typeof device.getCapabilities === "function" ? device.getCapabilities().facingMode || [] : [];
        if (modes.includes("user")) {
            return "front";
        }
        if (modes.includes("environment")) {
            return "back";
        }
        return "external";
    }

    // The browser names the cameras only once the page holds the permission, which the plugin asks for first.
    static async listCameras() {
        const devices = await navigator.mediaDevices.enumerateDevices();
        const cameras = devices.filter((device) => device.kind === "videoinput");
        return cameras.map((device) => ({ id: device.deviceId, name: device.label, facing: DeviceCameraPlugin.facingOf(device) }));
    }

    // The constraints of the camera that the app asks for by its id, by the way it faces or the default camera of the browser, at the size closest to the one it asks for.
    static async constraintsFor(params) {
        const video = { width: { ideal: params.width }, height: { ideal: params.height } };
        if (params.camera) {
            return { ...video, deviceId: { exact: params.camera } };
        }
        if (params.facing === "external") {
            const external = (await DeviceCameraPlugin.listCameras()).find((camera) => camera.facing === "external");
            if (!external) {
                throw DeviceCameraPlugin.failure('This device has no camera that faces "external".', "noCamera");
            }
            return { ...video, deviceId: { exact: external.id } };
        }
        if (params.facing) {
            return { ...video, facingMode: { exact: DeviceCameraPlugin.kFacingModes[params.facing] } };
        }
        return video;
    }

    static describeMissing(params) {
        if (params.camera) {
            return `This device has no camera with the id "${params.camera}". The function "device-camera.cameras" lists the cameras.`;
        }
        return params.facing ? `This device has no camera that faces "${params.facing}".` : "This device has no camera.";
    }

    // Draws the frame of the front camera mirrored, like the camera apps of phones show it.
    static mirrored(running) {
        const { video } = running;
        if (!running.canvas || running.canvas.width !== video.videoWidth || running.canvas.height !== video.videoHeight) {
            running.canvas = new OffscreenCanvas(video.videoWidth, video.videoHeight);
            running.drawing = running.canvas.getContext("2d");
        }
        running.drawing.setTransform(-1, 0, 0, 1, video.videoWidth, 0);
        running.drawing.drawImage(video, 0, 0);
        return running.canvas;
    }

    // Pushes the frame of the video into the stream and waits for the next one, while the capture runs.
    static pushFrames(stream, running) {
        if (!running.running) {
            return;
        }
        if (running.video.readyState >= running.video.HAVE_CURRENT_DATA) {
            stream.push(running.mirror ? DeviceCameraPlugin.mirrored(running) : running.video);
        }
        const next = () => DeviceCameraPlugin.pushFrames(stream, running);
        if (typeof running.video.requestVideoFrameCallback === "function") {
            running.video.requestVideoFrameCallback(next);
        } else {
            requestAnimationFrame(next);
        }
    }

    start(context) {
        this.context = context;

        Permissions.add(context, {
            name: "camera",
            capability: "the camera",
            needs: { secureContext: true, api: "navigator.mediaDevices.getUserMedia", permissionsPolicy: "camera" },
            query: "camera",
            request: DeviceCameraPlugin.requestCamera,
        });

        this.stream = context.openVideoStream("camera");
        this.capture = null;
        // Counts the starts, stops and resets, so a start that awaits the permission or the camera learns that a later call took its place.
        this.requests = 0;

        // Every app that loads the Lua API sends `reset`, so a capture that an earlier app of the page left running stops.
        context.addHandler("reset", () => {
            this.requests += 1;
            this.stopCapture();
            return null;
        });

        context.addHandler("cameras", () => this.cameras());
        context.addHandler("start", (params) => this.startCapture(params));

        context.addHandler("stop", () => {
            this.requests += 1;
            this.stopCapture();
            return null;
        });

        context.addHandler("takePhoto", () => this.takePhoto());
    }

    requireCurrent(request, media) {
        if (request === this.requests) {
            return;
        }
        if (media) {
            media.getTracks().forEach((track) => track.stop());
        }
        throw DeviceCameraPlugin.failure("The camera stopped or started again before this start ended.", "cancelled");
    }

    // The page stops the plugin when the runtime ends or the page unloads for good, so the camera turns off and a start that still awaits it ends.
    stop() {
        this.requests += 1;
        this.stopCapture();
    }

    stopCapture() {
        if (!this.capture) {
            return;
        }
        this.capture.running = false;
        this.capture.media.getTracks().forEach((track) => track.stop());
        this.capture = null;
    }

    async cameras() {
        await Permissions.require(this.context, "camera");
        return DeviceCameraPlugin.listCameras();
    }

    async startCapture(params) {
        this.requests += 1;
        const request = this.requests;
        await Permissions.require(this.context, "camera");
        const constraints = await DeviceCameraPlugin.constraintsFor(params);
        this.requireCurrent(request, null);
        this.stopCapture();

        let media;
        try {
            media = await navigator.mediaDevices.getUserMedia({ video: constraints });
        } catch (error) {
            if (error.name === "OverconstrainedError" || error.name === "NotFoundError") {
                throw DeviceCameraPlugin.failure(DeviceCameraPlugin.describeMissing(params), "noCamera");
            }
            throw DeviceCameraPlugin.failure(`The camera did not start: ${error.message}`, "cameraFailed");
        }

        const track = media.getVideoTracks()[0];
        const settings = track.getSettings();
        const video = document.createElement("video");
        video.muted = true;
        video.playsInline = true;
        video.srcObject = media;
        await video.play();
        this.requireCurrent(request, media);

        const running = { media, video, running: true, mirror: settings.facingMode === "user", canvas: null, drawing: null };
        track.addEventListener("ended", () => {
            if (this.capture === running) {
                this.stopCapture();
                this.context.emit("stopped", { message: "The camera went away, such as when the person unplugged it or turned it off in the browser.", code: "cameraFailed" });
            }
        });
        this.capture = running;
        DeviceCameraPlugin.pushFrames(this.stream, running);
        const device = (await DeviceCameraPlugin.listCameras()).find((camera) => camera.id === settings.deviceId);
        return { id: settings.deviceId || "", name: track.label, facing: device ? device.facing : "external", width: video.videoWidth, height: video.videoHeight };
    }

    async takePhoto() {
        const capture = this.capture;
        if (!capture) {
            throw DeviceCameraPlugin.failure('The camera is off. Call "device-camera.start" first.', "cameraOff");
        }
        const { video } = capture;
        if (video.videoWidth === 0) {
            throw DeviceCameraPlugin.failure("The camera has no frame yet.", "noFrame");
        }
        const canvas = new OffscreenCanvas(video.videoWidth, video.videoHeight);
        canvas.getContext("2d").drawImage(capture.mirror ? DeviceCameraPlugin.mirrored(capture) : video, 0, 0);
        const blob = await canvas.convertToBlob({ type: "image/jpeg", quality: 0.85 });
        return { jpeg: new Uint8Array(await blob.arrayBuffer()), width: canvas.width, height: canvas.height };
    }
}
