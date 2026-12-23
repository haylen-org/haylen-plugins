// Web part of the Local Notifications plugin, built on the Notification API. A page without a service worker keeps no notification that waits once it closes and cannot list the notifications that the browser shows, so the plugin waits for each notification with a timer of the page, shows it while the page stays open, and answers `delivered` with the code `unsupported`.
import Permissions from "haylen-plugin:system-permissions";

export default class LocalNotificationsPlugin {
    // The longest delay of `setTimeout`, about 24 days, past which the page sets one timer after another.
    static kLongestTimeout = 2147483647;

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The Notification API names the state of a permission that it has not asked for yet `default`, and the states `granted` and `denied` as the System Permissions plugin does.
    static stateOf(permission) {
        return permission === "default" ? "prompt" : permission;
    }

    static describe(entry) {
        return { id: entry.id, title: entry.title, body: entry.body, date: entry.date, data: entry.data };
    }

    start(context) {
        this.context = context;
        this.waiting = new Map();
        this.shown = new Map();

        Permissions.add(context, {
            name: "notifications",
            capability: "notifications",
            needs: { secureContext: true, api: "Notification" },
            check: () => LocalNotificationsPlugin.stateOf(Notification.permission),
            request: async () => LocalNotificationsPlugin.stateOf(await Notification.requestPermission()),
        });

        context.addHandler("schedule", (params) => this.schedule(params));

        context.addHandler("cancel", (params) => {
            this.forget(params.id);
            return {};
        });

        context.addHandler("cancelAll", () => this.cancelAll());
        context.addHandler("pending", () => this.pending());

        context.addHandler("delivered", () => {
            throw LocalNotificationsPlugin.failure("A page without a service worker cannot list the notifications that the browser shows.", "unsupported");
        });
    }

    forget(id) {
        const entry = this.waiting.get(id);
        if (entry) {
            clearTimeout(entry.timer);
            this.waiting.delete(id);
        }
        this.shown.get(id)?.close();
    }

    // The tag of a notification replaces the one of the same id that the browser still shows, and its click brings the page to the front and reaches the app as `opened`. Browsers on phones, such as Chrome on Android, show notifications only through a service worker and throw a `TypeError` here, which the console reports.
    show(entry) {
        this.waiting.delete(entry.id);
        let notification = null;
        try {
            notification = new Notification(entry.title, { body: entry.body, silent: !entry.sound, tag: "local-notifications." + entry.id });
        } catch (error) {
            console.warn(`The notification "${entry.id}" did not show, because this browser shows notifications only through a service worker, which the page of the app has not: ${error.message}`);
            return;
        }
        this.shown.set(entry.id, notification);
        notification.addEventListener("close", () => {
            if (this.shown.get(entry.id) === notification) {
                this.shown.delete(entry.id);
            }
        });
        notification.addEventListener("click", () => {
            window.focus();
            notification.close();
            this.context.emit("opened", { id: entry.id, data: entry.data }, { retain: true });
        });
    }

    wait(entry) {
        const delay = entry.date * 1000 - Date.now();
        if (delay > LocalNotificationsPlugin.kLongestTimeout) {
            entry.timer = setTimeout(() => this.wait(entry), LocalNotificationsPlugin.kLongestTimeout);
            return;
        }
        entry.timer = setTimeout(() => this.show(entry), Math.max(0, delay));
    }

    async schedule(params) {
        await Permissions.require(this.context, "notifications");
        this.forget(params.id);
        const date = params.date ?? Date.now() / 1000 + params.seconds;
        const entry = { id: params.id, title: params.title, body: params.body, date, sound: params.sound, data: params.data ?? null };
        this.waiting.set(entry.id, entry);
        this.wait(entry);
        return { id: entry.id, date };
    }

    cancelAll() {
        for (const id of new Set([...this.waiting.keys(), ...this.shown.keys()])) {
            this.forget(id);
        }
        return {};
    }

    pending() {
        const entries = [...this.waiting.values()];
        entries.sort((first, second) => first.date - second.date);
        return entries.map(LocalNotificationsPlugin.describe);
    }
}
