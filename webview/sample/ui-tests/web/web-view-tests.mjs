// The page of the package talks with the app both ways, takes the keyboard from the app and gives it back, answers the scripts of the app and gives its place to a page of the web, which the log of the app and the frame of the page show. A browser tells a page no history of its frames, so the test comes back with the button of the local page.
export default class WebViewTests {
    static kReady = "The page is ready.";
    // The middle of the button of the page in the pixels of the page of the app, or null while the frame shows another page, whose document the browser keeps from the app.
    static kButton = `(() => {
        const frame = document.querySelector("[id^='haylen-native-view-'] iframe");
        const button = frame?.contentDocument?.getElementById("tap");
        if (!button) {
            return null;
        }
        const outer = frame.getBoundingClientRect();
        const inner = button.getBoundingClientRect();
        return { x: outer.left + inner.left + inner.width / 2, y: outer.top + inner.top + inner.height / 2 };
    })()`;

    async testThePageTalksWithTheApp(page) {
        await page.waitFor(WebViewTests.kReady);
        await page.click("Send message");
        await page.waitFor('The page answered: Got "Hello number 1 from Lua"');
        await WebViewTests.tap(page);
        await page.waitFor("Taps of the page: 1.");
        await page.saveScreenshot("web-view-page");
    }

    async testTheKeyboardFollowsThePageAndTheApp(page) {
        await page.waitFor(WebViewTests.kReady);
        await WebViewTests.tap(page);
        await page.waitFor("Taps of the page: 1.");
        await page.press("Enter");
        await page.waitFor("Taps of the page: 2.");

        await page.click("Send message");
        await page.waitFor('The page answered: Got "Hello number 1 from Lua"');
        await page.press("Enter");
        await page.waitFor('The page answered: Got "Hello number 2 from Lua"');
        if ((await page.element("Taps of the page: 3.")) !== null) {
            throw new Error("The key that presses a button of the app reached the page too.");
        }
    }

    async testAScriptReturnsItsValue(page) {
        await page.waitFor(WebViewTests.kReady);
        await page.click("Run script");
        await page.waitFor('The script returned "Haylen Web Page".');
    }

    async testAPageOfTheWebTakesThePlaceOfTheLocalPage(page) {
        await page.waitFor(WebViewTests.kReady);
        await page.click("Page of the web");
        await page.waitFor("Loaded https://example.com/");
        await page.waitUntil("The frame still shows the local page.", async () => (await page.session.evaluate(WebViewTests.kButton)) === null);
        await page.click("Local page");
        await page.waitUntil("The frame does not show the local page again.", () => page.session.evaluate(WebViewTests.kButton));
    }

    // Clicks the button of the page, which lies in a frame of its own that the accessibility tree of the page of the app leaves out.
    static async tap(page) {
        const point = await page.waitUntil("The page shows no button in its frame.", () => page.session.evaluate(WebViewTests.kButton));
        await page.mouse("mouseMoved", point);
        await page.mouse("mousePressed", point, { button: "left", clickCount: 1 });
        await page.mouse("mouseReleased", point, { button: "left", clickCount: 1 });
    }
}
