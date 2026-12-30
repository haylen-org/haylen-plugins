// The browser delivers a message through the debugging protocol as a push service does, so the service worker of the site shows its notification and the page of the app hears it.
export default class PushNotificationsTests {
    static kMessage = { title: "New level", body: "The reef is open.", data: { screen: "reef" } };
    static kWaitSeconds = 10;

    // The registration of the service worker of the site once the worker runs, whose id the browser wants with a message. The extensions that the browser brings have workers of their own.
    static async findRegistration(page, origin) {
        let found;
        page.session.listen("ServiceWorker.workerVersionUpdated", ({ versions }) => {
            found = versions.find((version) => version.scriptURL.startsWith(origin) && version.status === "activated") ?? found;
        });
        await page.session.send("ServiceWorker.enable");
        await page.waitUntil("The site started no service worker.", () => found !== undefined, PushNotificationsTests.kWaitSeconds);
        return found;
    }

    static setNotifications(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "notifications" }, setting });
    }

    async testAMessageReachesTheAppInFront(page) {
        await PushNotificationsTests.setNotifications(page, "granted");
        const { result } = await page.session.send("Runtime.evaluate", { expression: "location.origin", returnByValue: true });
        const registration = await PushNotificationsTests.findRegistration(page, result.value);
        await page.session.send("ServiceWorker.deliverPushMessage", { origin: result.value, registrationId: registration.registrationId, data: JSON.stringify(PushNotificationsTests.kMessage) });
        await page.waitForStart('Received: title "New level", body "The reef is open.", data {"screen":"reef"}, silent false');
    }

    async testASubscriptionNeedsThePermission(page) {
        await PushNotificationsTests.setNotifications(page, "denied");
        await page.click("Subscribe");
        await page.waitForStart('Subscribe failed with the code "denied": The person has not allowed notifications');
    }
}
