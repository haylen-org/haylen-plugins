// The microphone that the browser simulates records once the person allows it and its level follows its beeps, and a microphone that the person refused fails with its reason.
export default class DeviceMicrophoneTests {
    static kStart = 'The call "deviceMicrophone.startAsync({owner = self})"';
    static kSilence = "Level 0.000";

    // The settings of the site hold the answer of the person, which the test gives through the debugging protocol.
    static answer(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "microphone" }, setting });
    }

    async testTheMicrophoneRecordsOnceThePersonAllowsIt(page) {
        await DeviceMicrophoneTests.answer(page, "denied");
        await page.click("Start at 48000 Hz");
        await page.waitForStart(`${DeviceMicrophoneTests.kStart} failed with "denied": `);

        await DeviceMicrophoneTests.answer(page, "granted");
        await page.click("Start at 48000 Hz");
        await page.waitForStart(`${DeviceMicrophoneTests.kStart} answered {`);
        await page.waitUntil("The level of the microphone stays at zero.", async () => (await page.elements()).some((element) => element.name.startsWith("Level ") && element.name !== DeviceMicrophoneTests.kSilence));
    }
}
