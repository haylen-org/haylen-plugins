// Web part of the Haptics plugin. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin. Browsers vibrate phones through the Vibration API and offer pages no haptic engine.
export default class HapticsPlugin {
    start(context) {
        this.context = context;
        context.addHandler("vibrate", (params) => this.vibrate(params));
        context.addHandler("impact", HapticsPlugin.unsupported);
        context.addHandler("selection", HapticsPlugin.unsupported);
        context.addHandler("notification", HapticsPlugin.unsupported);
    }

    static unsupported() {
        throw Object.assign(new Error("Browsers offer pages no haptic engine, only the vibration of \"haptics.vibrate\"."), { code: "unsupported" });
    }

    // Answers `haptics.vibrate` with `true` once the device vibrates. A browser vibrates only after an input of the person, such as a tap, and refuses before, which fails with the code `denied`.
    vibrate(params) {
        this.context.require({ api: "navigator.vibrate" });

        const milliseconds = Math.max(1, Math.round(params.seconds * 1000));
        if (!navigator.vibrate(milliseconds)) {
            throw Object.assign(new Error("The browser vibrates only after an input of the person, such as a tap."), { code: "denied" });
        }
        return true;
    }
}
