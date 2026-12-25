// The browser delivers a message through the debugging protocol as a push service does, so the service worker of the site shows its notification and the page of the app hears it.
export default class PushNotificationsTests {
    static kMessage = { title: "New level", body: "The reef is open.", data: { screen: "reef" } };
    static kWaitSeconds = 10;

    // The registration of the service worker of the site, whose id the browser wants with a message.
    static async findRegistration(page) {
        let found;
        page.session.listen("ServiceWorker.workerRegistrationUpdated", ({ registrations }) => {
            found = registrations.find((registration) => !registration.isDeleted) ?? found;
        });
        await page.session.send("ServiceWorker.enable");
        await page.waitUntil("The site registered no service worker.", () => found !== undefined, PushNotificationsTests.kWaitSeconds);
        return found;
    }

    static setNotifications(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "notifications" }, setting });
    }

    async testAMessageReachesTheAppInFront(page) {
        await PushNotificationsTests.setNotifications(page, "granted");
        const registration = await PushNotificationsTests.findRegistration(page);
        const { result } = await page.session.send("Runtime.evaluate", { expression: "location.origin", returnByValue: true });
        await page.session.send("ServiceWorker.deliverPushMessage", { origin: result.value, registrationId: registration.registrationId, data: JSON.stringify(PushNotificationsTests.kMessage) });
        await page.waitForStart('Received: title "New level", body "The reef is open.", data {"screen":"reef"}, silent false');
    }

    async testASubscriptionNeedsThePermission(page) {
        await PushNotificationsTests.setNotifications(page, "denied");
        await page.click("Subscribe");
        await page.waitForStart('Subscribe failed with the code "denied": The person has not allowed notifications');
    }
}
