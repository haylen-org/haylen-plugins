// Web part of the Push Notifications plugin, built on the Push API. The browser keeps the subscription, and the script `push-notifications-worker.js` in the service worker of the site receives the messages and the taps, also while the page is closed, and hands them to this module. The plugin `local-notifications` owns the permission that a subscription needs, so the app asks for it with `localNotifications.requestPermissionAsync()`.
export default class PushNotificationsPlugin {
    static kNeeds = { secureContext: true, api: ["Notification", "PushManager", "navigator.serviceWorker"] };

    // The names that the worker shares with this module.
    static kPlugin = "push-notifications";
    static kCache = "haylen-push-notifications";
    static kTap = "tap";
    static kSettings = "settings";

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    static describe(subscription) {
        const { endpoint, expirationTime, keys } = subscription.toJSON();
        const described = { service: "webPush", token: endpoint, keys };
        if (expirationTime) {
            described.expiresAt = expirationTime / 1000;
        }
        return described;
    }

    start(context) {
        this.context = context;
        context.addHandler("subscribe", () => this.subscribe());
        context.addHandler("unsubscribe", () => this.unsubscribe());

        // A browser without push runs the app without messages, and the calls tell why.
        if ("PushManager" in window && "serviceWorker" in navigator) {
            navigator.serviceWorker.addEventListener("message", (event) => this.hear(event.data));
            this.resume().catch((error) => console.warn("The plugin \"push-notifications\" could not read the subscription of the page: " + error.message));
        }
    }

    hear(message) {
        if (message?.plugin !== PushNotificationsPlugin.kPlugin) {
            return;
        }
        if (message.event === "renewed") {
            this.announce();
            return;
        }
        this.context.emit(message.event, message.payload, { retain: true });
    }

    // Leaves the worker the settings of the app, takes the tap that opened the page, and tells the app the subscription that the browser kept.
    async resume() {
        const cache = await caches.open(PushNotificationsPlugin.kCache);
        await cache.put(PushNotificationsPlugin.kSettings, new Response(JSON.stringify({ showInForeground: this.context.parameters.showInForeground })));
        const tap = await cache.match(PushNotificationsPlugin.kTap);
        if (tap) {
            await cache.delete(PushNotificationsPlugin.kTap);
            this.context.emit("opened", await tap.json(), { retain: true });
        }
        await this.announce();
    }

    async announce() {
        const registration = await this.context.serviceWorker();
        const subscription = await registration.pushManager.getSubscription();
        if (subscription) {
            this.context.emit("subscribed", PushNotificationsPlugin.describe(subscription), { retain: true });
        }
    }

    // The bytes of the key in the URL-safe Base64 of the subscription, without the padding that a key may carry.
    static encode(key) {
        const text = btoa(String.fromCharCode(...new Uint8Array(key)));
        return text.replaceAll("+", "-").replaceAll("/", "_").replaceAll("=", "");
    }

    async subscribe() {
        this.context.require(PushNotificationsPlugin.kNeeds);
        if (Notification.permission !== "granted") {
            throw PushNotificationsPlugin.failure("The person has not allowed notifications, which a push subscription of the web needs. Ask for them with \"localNotifications.requestPermissionAsync()\", which shows the prompt of the browser while the browser still asks, or the person allows them in the settings of the site.", "denied");
        }

        const registration = await this.context.serviceWorker();
        const vapidKey = this.context.parameters.vapidKey.replaceAll("=", "");
        try {
            // The browser keeps one subscription, which belongs to one key, so one of an earlier key ends first.
            const kept = await registration.pushManager.getSubscription();
            const key = kept?.options.applicationServerKey;
            if (kept && (!key || PushNotificationsPlugin.encode(key) !== vapidKey)) {
                await kept.unsubscribe();
            }
            const subscription = await registration.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: vapidKey });
            const described = PushNotificationsPlugin.describe(subscription);
            this.context.emit("subscribed", described, { retain: true });
            return described;
        } catch (error) {
            throw PushNotificationsPlugin.failure("The browser made no push subscription: " + error.message, "unavailable");
        }
    }

    async unsubscribe() {
        this.context.require(PushNotificationsPlugin.kNeeds);
        const registration = await this.context.serviceWorker();
        const subscription = await registration.pushManager.getSubscription();
        await subscription?.unsubscribe();
        return {};
    }
}
