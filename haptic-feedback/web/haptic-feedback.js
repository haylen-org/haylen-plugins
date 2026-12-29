// Web part of the Haptic Feedback plugin. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin. Browsers vibrate phones through the Vibration API and offer pages no haptic engine.
export default class HapticFeedbackPlugin {
    start(context) {
        this.context = context;
        this.vibrating = false;
        context.on("appStopping", () => this.stop());
        context.addHandler("vibrate", (params) => this.vibrate(params));
        context.addHandler("impact", HapticFeedbackPlugin.unsupported);
        context.addHandler("selection", HapticFeedbackPlugin.unsupported);
        context.addHandler("notification", HapticFeedbackPlugin.unsupported);
    }

    // The page stops the plugin when the runtime ends or the page unloads for good, and a vibration ends with its app too.
    stop() {
        if (this.vibrating) {
            this.vibrating = false;
            navigator.vibrate(0);
        }
    }

    static unsupported() {
        throw Object.assign(new Error("Browsers offer pages no haptic engine, only the vibration of \"hapticFeedback.vibrateAsync\"."), { code: "unsupported" });
    }

    // Answers `haptic-feedback.vibrate` with `true` once the device vibrates. A browser vibrates only after an input of the person, such as a tap, and refuses before, which fails with the code `denied`.
    vibrate(params) {
        this.context.require({ api: "navigator.vibrate" });

        const milliseconds = Math.max(1, Math.round(params.seconds * 1000));
        if (!navigator.vibrate(milliseconds)) {
            throw Object.assign(new Error("The browser vibrates only after an input of the person, such as a tap."), { code: "denied" });
        }
        this.vibrating = true;
        return true;
    }
}
