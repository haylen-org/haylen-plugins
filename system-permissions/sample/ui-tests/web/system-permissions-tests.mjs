// The permission of notifications, which the browser keeps for each site, answers the check, the request and the use of the app as the person changes it in the settings of the site, and the other permissions of the sample answer their one state.
export default class SystemPermissionsTests {
    static kStates = [
        ["held", "granted"],
        ["refused", "denied"],
        ["untold", "unknown"],
    ];
    static kAbsent = 'failed with "unsupported": The sample has the permission "absent" on no device.';

    // The test sets the permission of notifications of the site through the debugging protocol, as the person does in the settings of the site.
    static setNotifications(page, setting) {
        return page.session.send("Browser.setPermission", { permission: { name: "notifications" }, setting });
    }

    static async press(page, button, line) {
        await page.click(button);
        await page.waitForStart(line);
    }

    async testThePermissionOfTheBrowserFollowsTheSettingsOfTheSite(page) {
        await SystemPermissionsTests.setNotifications(page, "prompt");
        await SystemPermissionsTests.press(page, "Check systemPermissions.stateAsync('asked')", `The call "systemPermissions.stateAsync('asked')" answered "prompt".`);
        await SystemPermissionsTests.setNotifications(page, "denied");
        await SystemPermissionsTests.press(page, "Check asked", `The call "states.permissionAsync('asked')" answered "denied".`);
        await SystemPermissionsTests.press(page, "Ask for asked", `The call "states.requestPermissionAsync('asked')" answered "denied".`);
        await SystemPermissionsTests.press(page, "Use asked", `The call "states.use('asked')" failed with "denied": The person has not allowed notifications.`);
        await SystemPermissionsTests.setNotifications(page, "granted");
        await SystemPermissionsTests.press(page, "Check asked", `The call "states.permissionAsync('asked')" answered "granted".`);
        await SystemPermissionsTests.press(page, "Ask for asked", `The call "states.requestPermissionAsync('asked')" answered "granted".`);
        await SystemPermissionsTests.press(page, "Use asked", `The call "states.use('asked')" answered: The plugin used the permission "asked".`);
    }

    async testEveryOtherStateAnswers(page) {
        for (const [name, state] of SystemPermissionsTests.kStates) {
            await SystemPermissionsTests.press(page, `Check ${name}`, `The call "states.permissionAsync('${name}')" answered "${state}".`);
            await SystemPermissionsTests.press(page, `Ask for ${name}`, `The call "states.requestPermissionAsync('${name}')" answered "${state}".`);
        }
        await SystemPermissionsTests.press(page, "Use held", `The call "states.use('held')" answered: The plugin used the permission "held".`);
        await SystemPermissionsTests.press(page, "Use untold", `The call "states.use('untold')" answered: The plugin used the permission "untold".`);
        await SystemPermissionsTests.press(page, "Use refused", `The call "states.use('refused')" failed with "denied": The person has not allowed the permission "refused" of the sample.`);
        await SystemPermissionsTests.press(page, "Check absent", `The call "states.permissionAsync('absent')" ${SystemPermissionsTests.kAbsent}`);
        await SystemPermissionsTests.press(page, "Use absent", `The call "states.use('absent')" ${SystemPermissionsTests.kAbsent}`);
    }
}
