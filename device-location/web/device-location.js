// Web part of the Device Location plugin: one fix of `navigator.geolocation`, or every change while the app watches, sent batched as the event `changed`, and the permissions `location`, `preciseLocation` and `backgroundLocation`, which the browser offers only to secure pages. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin, after the module of the System Permissions plugin, which adds and asks for the permissions.
import Permissions from "haylen-plugin:system-permissions";

export default class DeviceLocationPlugin {
    static kRequestMilliseconds = 30000;
    static kForegroundOnly = "A page reads the location only while it shows.";
    static kRefusal = "The person has not allowed the location. Ask for it with \"deviceLocation.requestPermissionAsync('location')\", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.";
    static kEarthRadius = 6371000;

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // Browsers measure the altitude above the ellipsoid of WGS 84 and not above the sea, so a place leaves it out.
    static place(position) {
        const { coords } = position;
        const answer = { latitude: coords.latitude, longitude: coords.longitude, accuracy: coords.accuracy, timestamp: position.timestamp / 1000 };
        if (coords.speed !== null && !Number.isNaN(coords.speed)) {
            answer.speed = coords.speed;
        }
        if (coords.heading !== null && !Number.isNaN(coords.heading)) {
            answer.heading = coords.heading;
        }
        return answer;
    }

    static failed(error) {
        if (error.code === error.PERMISSION_DENIED) {
            return DeviceLocationPlugin.failure(DeviceLocationPlugin.kRefusal, "denied");
        }
        return DeviceLocationPlugin.failure(`The location is unknown: ${error.message}`, "locationUnknown");
    }

    // A fix that may come from the cache asks the person, and a fix that does not come in time leaves the state unknown, since the person may still answer.
    static requestLocation() {
        return new Promise((resolve) => {
            const allowed = () => resolve("granted");
            const refused = (error) => resolve(error.code === error.PERMISSION_DENIED ? "denied" : "unknown");
            navigator.geolocation.getCurrentPosition(allowed, refused, { maximumAge: Infinity, timeout: DeviceLocationPlugin.kRequestMilliseconds });
        });
    }

    // Reads one fix, which fails with the code `timeout` once the seconds of the call pass without one.
    static currentPlace(precise, timeout) {
        return new Promise((resolve, reject) => {
            const located = (position) => resolve(DeviceLocationPlugin.place(position));
            const missed = (error) => reject(error.code === error.TIMEOUT ? DeviceLocationPlugin.failure(`No fix of the location came within ${timeout} seconds.`, "timeout") : DeviceLocationPlugin.failed(error));
            navigator.geolocation.getCurrentPosition(located, missed, { enableHighAccuracy: precise, timeout: timeout * 1000 });
        });
    }

    // The distance in meters along the surface of the Earth, with the formula of the haversine.
    static distanceBetween(from, to) {
        const radians = Math.PI / 180;
        const latitude = (to.latitude - from.latitude) * radians;
        const longitude = (to.longitude - from.longitude) * radians;
        const haversine = Math.sin(latitude / 2) ** 2 + Math.cos(from.latitude * radians) * Math.cos(to.latitude * radians) * Math.sin(longitude / 2) ** 2;
        return 2 * DeviceLocationPlugin.kEarthRadius * Math.asin(Math.sqrt(haversine));
    }

    start(context) {
        this.context = context;
        this.watching = null;
        // Counts the watches, the stops and the ends of apps, so a watch that awaits the permission learns that a later call took its place.
        this.requests = 0;

        const needs = { secureContext: true, api: "navigator.geolocation", permissionsPolicy: "geolocation" };
        Permissions.add(context, { name: "location", capability: "the location", needs, query: "geolocation", request: DeviceLocationPlugin.requestLocation });
        // A browser offers one location, whose precision it decides, so the precise location is the location.
        Permissions.add(context, { name: "preciseLocation", capability: "the precise location", needs, query: "geolocation", request: DeviceLocationPlugin.requestLocation });
        Permissions.add(context, {
            name: "backgroundLocation",
            capability: "the location in the background",
            check: () => ({ state: "unsupported", message: DeviceLocationPlugin.kForegroundOnly }),
            request: () => ({ state: "unsupported", message: DeviceLocationPlugin.kForegroundOnly }),
        });

        // The updates end with the app that started them, while the plugin lives as long as the page.
        context.on("appStopping", () => this.stop());

        context.addHandler("current", (params) => this.current(params));
        context.addHandler("watch", (params) => this.watch(params));

        context.addHandler("stop", () => {
            this.stop();
            return null;
        });
    }

    // The page stops the plugin when the runtime ends or the page unloads for good, so the watch of the position ends.
    stop() {
        this.requests += 1;
        this.stopWatching();
    }

    stopWatching() {
        if (this.watching !== null) {
            navigator.geolocation.clearWatch(this.watching);
            this.watching = null;
        }
    }

    async current(params) {
        await Permissions.require(this.context, params.precise ? "preciseLocation" : "location");
        return DeviceLocationPlugin.currentPlace(params.precise, params.timeout);
    }

    // The browser has no distance between updates, so the page sends a place only once it lies the distance away from the last one it sent.
    async watch(params) {
        if (params.background) {
            throw DeviceLocationPlugin.failure(DeviceLocationPlugin.kForegroundOnly, "unsupported");
        }

        const context = this.context;
        this.requests += 1;
        const request = this.requests;
        await Permissions.require(context, params.precise ? "preciseLocation" : "location");
        if (request !== this.requests) {
            throw DeviceLocationPlugin.failure("The watch of the location stopped or started again before this one began.", "cancelled");
        }
        this.stopWatching();

        let last = null;
        const changed = (position) => {
            const next = DeviceLocationPlugin.place(position);
            if (last && DeviceLocationPlugin.distanceBetween(last, next) < params.distance) {
                return;
            }
            last = next;
            context.emit("changed", next, { batched: true });
        };

        const ended = (error) => {
            if (error.code !== error.PERMISSION_DENIED) {
                return;
            }
            this.stopWatching();
            context.emit("stopped", { message: DeviceLocationPlugin.kRefusal, code: "denied" });
        };

        this.watching = navigator.geolocation.watchPosition(changed, ended, { enableHighAccuracy: params.precise });
        return null;
    }
}
