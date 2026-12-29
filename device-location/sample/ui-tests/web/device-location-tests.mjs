// The place that the browser simulates reaches one fix and the updates of the app, and a location that the person refused fails with its reason.
export default class DeviceLocationTests {
    static kPlace = { latitude: 48.85837, longitude: 2.29448, accuracy: 5 };
    static kFix = 'The call "deviceLocation.currentAsync()" answered {';

    // The settings of the site hold the answer of the person, which the test gives through the debugging protocol.
    static answer(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "geolocation" }, setting });
    }

    async testThePlaceReachesTheApp(page) {
        await DeviceLocationTests.answer(page, "granted");
        await page.session.send("Emulation.setGeolocationOverride", DeviceLocationTests.kPlace);
        await page.click("Read the location");
        const fix = await page.waitForStart(DeviceLocationTests.kFix);
        if (!fix.includes("48.858") || !fix.includes("2.294")) {
            throw new Error(`The fix "${fix}" is not the simulated place.`);
        }

        await page.click("Watch every 10 meters");
        await page.waitFor('Update 1 of "deviceLocation.watchAsync".');
        await page.session.send("Emulation.setGeolocationOverride", { ...DeviceLocationTests.kPlace, latitude: 48.86 });
        await page.waitFor('Update 2 of "deviceLocation.watchAsync".');
    }

    async testARefusedLocationFails(page) {
        await DeviceLocationTests.answer(page, "denied");
        await page.click("Read the location");
        await page.waitForStart('The call "deviceLocation.currentAsync()" failed with "denied": ');
    }
}
