// Web part of the Motion Sensors plugin: the `devicemotion` and `deviceorientation` events of the page, which browsers fire only in secure pages and at the rate of the device. Safari asks the person first, only during a tap or a click, and keeps the answer until the page loads again, while Chromium tells the state of the accelerometer and the gyroscope, and the other browsers ask nothing. The page listens only while the sensors run and the page shows, and sends each reading to the app as the batched event `reading`, in the axes of the device in its natural orientation with the quarter turns of the screen, which the Lua API turns into the axes of the screen.
import Permissions from "haylen-plugin:system-permissions";

export default class MotionSensorsPlugin {
    static kRadiansPerDegree = Math.PI / 180;
    static kGestureMessage = "The browser asks for the motion sensors only during a tap or a click, so ask from one.";

    // Safari asks through `DeviceMotionEvent.requestPermission`, whose answer lasts until the page loads again.
    static kGated = typeof DeviceMotionEvent !== "undefined" && typeof DeviceMotionEvent.requestPermission === "function";

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    static async queryPermission(name) {
        if (!navigator.permissions || typeof navigator.permissions.query !== "function") {
            return null;
        }
        try {
            return (await navigator.permissions.query({ name })).state;
        } catch {
            return null;
        }
    }

    // The attitude of the angles in degrees that browsers report, which turn the device around z by alpha, then around its new x by beta, then around its new y by gamma.
    static multiply(a, b) {
        return [
            a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
            a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
            a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
            a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
        ];
    }

    static fromAngles(alpha, beta, gamma) {
        const z = (alpha * MotionSensorsPlugin.kRadiansPerDegree) / 2;
        const x = (beta * MotionSensorsPlugin.kRadiansPerDegree) / 2;
        const y = (gamma * MotionSensorsPlugin.kRadiansPerDegree) / 2;
        const aroundZ = [0, 0, Math.sin(z), Math.cos(z)];
        const aroundX = [Math.sin(x), 0, 0, Math.cos(x)];
        const aroundY = [0, Math.sin(y), 0, Math.cos(y)];
        return MotionSensorsPlugin.multiply(MotionSensorsPlugin.multiply(aroundZ, aroundX), aroundY);
    }

    // The angle of the screen grows as the device turns counterclockwise, which older Safari reports as `window.orientation`, with -90 for a clockwise turn.
    static quarterTurns() {
        const angle = screen.orientation ? screen.orientation.angle : Number(window.orientation) || 0;
        return ((Math.round(angle / 90) % 4) + 4) % 4;
    }

    // The attitude comes from the `deviceorientation` events, and the accelerometer and the gyroscope from the `devicemotion` events.
    static hasEvent(name) {
        return name === "attitude" ? typeof DeviceOrientationEvent !== "undefined" : typeof DeviceMotionEvent !== "undefined";
    }

    static describeList(names) {
        const quoted = names.map((name) => `"${name}"`);
        return quoted.length === 1 ? quoted[0] : quoted.slice(0, -1).join(", ") + " and " + quoted[quoted.length - 1];
    }

    start(context) {
        this.context = context;
        this.permission = MotionSensorsPlugin.kGated ? "prompt" : "granted";
        this.askedOutsideGesture = false;
        this.session = 0;
        this.running = [];
        this.motionListener = (event) => this.readMotion(event);
        this.orientationListener = (event) => this.readOrientation(event);

        Permissions.add(context, {
            name: "motion",
            capability: "the motion sensors",
            needs: { secureContext: true, permissionsPolicy: ["accelerometer", "gyroscope"] },
            unavailable: () => (typeof DeviceMotionEvent === "undefined" ? "The browser reads no motion sensors." : null),
            check: () => this.state(),
            request: () => this.request(),
        });

        // A hidden page gets no readings, so the page stops listening until it shows again.
        document.addEventListener("visibilitychange", () => {
            if (this.running.length > 0) {
                this.listen(document.visibilityState === "visible");
            }
        });

        // The app holds the watch of a session while its sensors run, and gives it up to stop them, which the end of the app does too.
        context.addHandler("watch", (params, { signal }) => {
            this.session = params.session;
            return this.waitForAbort(params.session, signal);
        });

        context.addHandler("start", (params) => this.startSensors(params));
    }

    async state() {
        if (MotionSensorsPlugin.kGated) {
            return this.permission;
        }
        const queried = await Promise.all([MotionSensorsPlugin.queryPermission("accelerometer"), MotionSensorsPlugin.queryPermission("gyroscope")]);
        const states = queried.filter((value) => value !== null);
        if (states.includes("denied")) {
            return "denied";
        }
        return states.every((value) => value === "granted") ? "granted" : "prompt";
    }

    // Safari shows its prompt only during a tap or a click, and a request outside one leaves the person unasked, which answers `prompt`.
    async request() {
        if (!MotionSensorsPlugin.kGated) {
            return this.state();
        }
        try {
            const answer = await DeviceMotionEvent.requestPermission();
            this.permission = answer === "granted" ? "granted" : "denied";
            this.askedOutsideGesture = false;
        } catch (error) {
            this.askedOutsideGesture = error && error.name === "NotAllowedError";
        }
        return this.permission;
    }

    send(sensor, values) {
        this.context.emit("reading", { session: this.session, sensor, x: values[0], y: values[1], z: values[2], w: values[3], turns: MotionSensorsPlugin.quarterTurns() }, { batched: true });
    }

    // Browsers measure the push that holds the device up in meters per second squared, as the Lua API reads it, and the rotation rate in degrees per second that they name alpha, beta and gamma for the x, y and z axes.
    readMotion(event) {
        const acceleration = event.accelerationIncludingGravity;
        if (this.running.includes("accelerometer") && acceleration && acceleration.x !== null && acceleration.y !== null && acceleration.z !== null) {
            this.send("accelerometer", [acceleration.x, acceleration.y, acceleration.z]);
        }
        const rate = event.rotationRate;
        if (this.running.includes("gyroscope") && rate && rate.alpha !== null && rate.beta !== null && rate.gamma !== null) {
            this.send("gyroscope", [rate.alpha * MotionSensorsPlugin.kRadiansPerDegree, rate.beta * MotionSensorsPlugin.kRadiansPerDegree, rate.gamma * MotionSensorsPlugin.kRadiansPerDegree]);
        }
    }

    readOrientation(event) {
        if (event.alpha !== null && event.beta !== null && event.gamma !== null) {
            this.send("attitude", MotionSensorsPlugin.fromAngles(event.alpha, event.beta, event.gamma));
        }
    }

    listen(on) {
        const change = on ? window.addEventListener : window.removeEventListener;
        if (this.running.includes("accelerometer") || this.running.includes("gyroscope")) {
            change.call(window, "devicemotion", this.motionListener);
        }
        if (this.running.includes("attitude")) {
            change.call(window, "deviceorientation", this.orientationListener);
        }
    }

    stopSensors() {
        this.listen(false);
        this.running = [];
    }

    // The watch of a session never resolves, and it rejects once the app gives it up, which stops the sensors of the session.
    waitForAbort(watched, signal) {
        return new Promise((resolve, reject) => {
            const aborted = () => {
                if (this.session === watched) {
                    this.stopSensors();
                    this.session = 0;
                }
                reject(MotionSensorsPlugin.failure("The app stopped the motion sensors.", "cancelled"));
            };
            signal.addEventListener("abort", aborted);
        });
    }

    async startSensors(params) {
        const absent = params.sensors.filter((name) => !MotionSensorsPlugin.hasEvent(name));
        if (absent.length > 0) {
            throw MotionSensorsPlugin.failure(`The browser has no motion ${absent.length === 1 ? "sensor" : "sensors"} ${MotionSensorsPlugin.describeList(absent)}.`, "unsupported");
        }

        try {
            await Permissions.require(this.context, "motion");
        } catch (error) {
            if (error.code === "denied" && this.askedOutsideGesture) {
                throw MotionSensorsPlugin.failure(MotionSensorsPlugin.kGestureMessage, "failed");
            }
            throw error;
        }
        if (this.session !== params.session) {
            throw MotionSensorsPlugin.failure("The app stopped the motion sensors before they started.", "cancelled");
        }

        this.stopSensors();
        this.running = params.sensors.slice();
        if (document.visibilityState === "visible") {
            this.listen(true);
        }
        return { sensors: params.sensors };
    }
}
