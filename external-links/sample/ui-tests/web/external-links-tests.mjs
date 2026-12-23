// A web page opens in a tab of its own, which the browser allows only right after the press of a person.
export default class ExternalLinksTests {
    static kAnswer = 'An app took "https://example.com" after ';

    // The new tab hides the page of the app, which draws no frame until the test brings it to the front again.
    async testAWebPageOpensInATab(page) {
        await page.click("Open a web page");
        await page.waitUntil("The browser opened no tab for the web page.", async () => {
            await page.session.send("Page.bringToFront");
            return (await page.elements()).some((element) => element.name.startsWith(ExternalLinksTests.kAnswer));
        });
    }
}
