// Web part of the App Tracking Transparency plugin. Browsers show no prompt for tracking, so the permission `tracking` answers `granted`. The web has no advertising identifier, so `advertisingId` fails with the code `unsupported`.
import Permissions from "haylen-plugin:system-permissions";

export default class AppTrackingTransparencyPlugin {
    start(context) {
        Permissions.add(context, {
            name: "tracking",
            capability: "tracking across the apps and websites of other companies",
            check: () => "granted",
            request: () => "granted",
        });

        context.addHandler("advertisingId", () => AppTrackingTransparencyPlugin.advertisingId());
    }

    static advertisingId() {
        throw Object.assign(new Error("The web has no advertising identifier."), { code: "unsupported" });
    }
}
