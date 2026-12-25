// The part of the Push Notifications plugin in the service worker of the site, which the browser starts for a message and for a tap, also while no page of the site is open. It shows the notification of each message, hands the messages and the taps to the page of the app, and keeps the tap that opens a page until that page starts.
class PushNotificationsWorker {
    static kCache = "haylen-push-notifications";
    static kTap = "tap";
    static kSettings = "settings";
    static kPlugin = "push-notifications";

    static install(worker) {
        const plugin = new PushNotificationsWorker(worker);
        worker.addEventListener("push", (event) => event.waitUntil(plugin.receive(event.data)));
        worker.addEventListener("notificationclick", (event) => plugin.click(event));
        worker.addEventListener("pushsubscriptionchange", (event) => event.waitUntil(plugin.renew(event)));
    }

    constructor(worker) {
        this.worker = worker;
    }

    // The server sends a JSON object with `title`, `body`, `icon` and `data`, and a text that is no such object becomes the body.
    static read(data) {
        const text = data ? data.text() : "";
        const plain = { title: "", body: text, data: {} };
        try {
            const message = JSON.parse(text);
            if (message === null || typeof message !== "object") {
                return plain;
            }
            return { title: String(message.title ?? ""), body: String(message.body ?? ""), icon: message.icon, data: message.data ?? {} };
        } catch {
            return plain;
        }
    }

    // The pages of the app, which live in the scope of the worker, the one in front first.
    async pages() {
        const pages = await this.worker.clients.matchAll({ type: "window", includeUncontrolled: true });
        const own = pages.filter((page) => page.url.startsWith(this.worker.registration.scope));
        return own.sort((first, second) => Number(second.focused) - Number(first.focused));
    }

    static post(page, event, payload) {
        page.postMessage({ plugin: PushNotificationsWorker.kPlugin, event, payload });
    }

    // Reads what the page left for the worker, which the browser ends whenever it idles, or `null`.
    static async readKept(key) {
        const cache = await caches.open(PushNotificationsWorker.kCache);
        const kept = await cache.match(key);
        return kept ? kept.json() : null;
    }

    // A page in front hears the message, and its notification shows too unless the app turned that off, while the browser has to see one for every message that no page in front takes.
    async receive(data) {
        const { icon, ...message } = PushNotificationsWorker.read(data);
        const pages = await this.pages();
        const front = pages.find((page) => page.visibilityState === "visible");
        if (front) {
            PushNotificationsWorker.post(front, "received", { ...message, silent: false });
        }

        const settings = await PushNotificationsWorker.readKept(PushNotificationsWorker.kSettings);
        if (!front || settings?.showInForeground !== false) {
            await this.worker.registration.showNotification(message.title, { body: message.body, icon, data: { pushNotification: message } });
        }
    }

    // Other plugins show notifications through the same worker, so only those of this plugin answer here.
    click(event) {
        const message = event.notification.data?.pushNotification;
        if (!message) {
            return;
        }
        event.notification.close();
        event.waitUntil(this.open({ ...message, silent: false }));
    }

    async open(message) {
        const [page] = await this.pages();
        if (page) {
            PushNotificationsWorker.post(page, "opened", message);
            await page.focus();
            return;
        }

        const cache = await caches.open(PushNotificationsWorker.kCache);
        await cache.put(PushNotificationsWorker.kTap, new Response(JSON.stringify(message)));
        await this.worker.clients.openWindow(this.worker.registration.scope);
    }

    // The push service of the browser ended the subscription, so the worker makes another one with the same key, which an open page reads at once and a closed one at its next start.
    async renew(event) {
        const key = event.oldSubscription?.options.applicationServerKey;
        const subscription = event.newSubscription ?? (key ? await this.worker.registration.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: key }) : null);
        if (!subscription) {
            return;
        }
        for (const page of await this.pages()) {
            PushNotificationsWorker.post(page, "renewed", {});
        }
    }
}

PushNotificationsWorker.install(self);
