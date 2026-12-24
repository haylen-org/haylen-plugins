from haylen_ui_test_case import HaylenUiTestCase


class WebViewTests(HaylenUiTestCase):
    """The page of the package talks with the app both ways, takes the keyboard from the app and gives it back, answers the scripts of the app, moves in its history and loads again, and a second page shows over it, hides and closes, which the log of the app and the pages show."""

    READY = "The page is ready."
    TAP = "Send a tap to the app"
    LINK = "Open a page of the web"
    SECOND = "A second page"

    def test_the_page_talks_with_the_app(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click("Send message")
        self.wait_for('The page answered: Got "Hello number 1 from Lua"')
        self.click(WebViewTests.TAP)
        self.wait_for("Taps of the page: 1.")
        self.save_screenshot("windows-web-view-page")

    def test_the_keyboard_follows_the_page_and_the_app(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click(WebViewTests.TAP)
        self.wait_for("Taps of the page: 1.")
        self.press(HaylenUiTestCase.VK_RETURN)
        self.wait_for("Taps of the page: 2.")

        self.click("Send message")
        self.wait_for('The page answered: Got "Hello number 1 from Lua"')
        self.press(HaylenUiTestCase.VK_RETURN)
        self.wait_for('The page answered: Got "Hello number 2 from Lua"')
        assert self.element("Taps of the page: 3.") is None, "The key that presses a button of the app reached the page too."

    def test_a_script_returns_its_value(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click("Run script")
        self.wait_for('The script returned "Haylen Web Page".')

    def test_the_history_goes_back_and_forward(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click(WebViewTests.LINK)
        self.wait_for("Loaded https://example.com/")
        self.wait_until("The first page still shows after its link.", lambda: self.element(WebViewTests.LINK) is None)
        self.click("Back")
        self.wait_for(WebViewTests.LINK)
        self.click("Forward")
        self.wait_until("The first page still shows after the button that goes forward.", lambda: self.element(WebViewTests.LINK) is None)

    def test_a_reload_starts_the_page_again(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click("Send message")
        self.wait_for("The app sent: Hello number 1 from Lua")
        self.click("Reload")
        self.wait_for("No message from the app yet.")

    def test_the_second_page_shows_hides_and_closes(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click("Show second page")
        self.wait_for(WebViewTests.SECOND)
        self.save_screenshot("windows-web-view-second-page")
        self.click("Hide second page")
        self.wait_until("The second page still shows after its button hid it.", lambda: self.element(WebViewTests.SECOND) is None)
        self.click("Show second page")
        self.wait_for(WebViewTests.SECOND)
        self.click("Close second page")
        self.wait_until("The second page still shows after its button closed it.", lambda: self.element(WebViewTests.SECOND) is None)
        self.wait_for(WebViewTests.TAP)
