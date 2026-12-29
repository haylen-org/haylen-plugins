// The camera that the browser simulates starts and takes a photo once the person allows it, and a camera that the person refused fails with its reason.
export default class DeviceCameraTests {
    static kStart = 'The call "deviceCamera.startAsync({owner = self})"';

    // The settings of the site hold the answer of the person, which the test gives through the debugging protocol.
    static answer(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "camera" }, setting });
    }

    async testTheCameraStartsAndTakesAPhotoOnceThePersonAllowsIt(page) {
        await DeviceCameraTests.answer(page, "denied");
        await page.click("Start the default camera");
        await page.waitForStart(`${DeviceCameraTests.kStart} failed with "denied": `);

        await DeviceCameraTests.answer(page, "granted");
        await page.click("Start the default camera");
        await page.waitForStart(`${DeviceCameraTests.kStart} answered {`);
        await page.click("Take a photo");
        await page.waitForStart('The call "deviceCamera.takePhotoAsync()" answered a photo of ');
        await page.saveScreenshot("camera");
    }
}
