import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

// A message of the page answers the button that the person pressed, and a file that the person picks reaches the app with its bytes.
export default class SystemDialogsTests {
    static kInput = "document.querySelector('input[type=file]')";

    async testAMessageAnswersTheButtonThePersonPressed(page) {
        await page.click("Show a message");
        await page.click("Discard");
        await page.waitFor("The person pressed button 2.");
    }

    // The test takes the place of the picker of the system, which a page never sees, and hands the file to the input of the page as the browser does.
    async testAPickedFileReachesTheApp(page) {
        const folder = mkdtempSync(join(tmpdir(), "haylen-system-dialogs-"));
        const file = join(folder, "notes.txt");
        writeFileSync(file, "Notes of the test.");
        await page.session.send("Page.setInterceptFileChooserDialog", { enabled: true });
        try {
            await page.click("Open files");
            const input = await page.waitUntil("The page asks for no file.", async () => (await page.session.send("Runtime.evaluate", { expression: SystemDialogsTests.kInput })).result?.objectId);
            await page.session.send("DOM.setFileInputFiles", { files: [file], objectId: input });
            await page.waitFor('The person picked "notes.txt" with 18 bytes.');
        } finally {
            rmSync(folder, { recursive: true });
        }
    }
}
