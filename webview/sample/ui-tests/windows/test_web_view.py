from haylen_ui_test_case import HaylenUiTestCase


class WebViewTests(HaylenUiTestCase):
    """The page of the package talks with the app both ways, takes the keyboard from the app and gives it back, answers the scripts of the app and goes back from a page of the web, which the log of the app and the page show."""

    READY = "The page is ready."
    TAP = "Send a tap to the app"
    LINK = "Open a page of the web"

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

    def test_the_back_button_goes_back_in_the_page(self) -> None:
        self.wait_for(WebViewTests.READY)
        self.click(WebViewTests.LINK)
        self.wait_for("Loaded https://example.com/")
        self.wait_until("The first page still shows after its link.", lambda: self.element(WebViewTests.LINK) is None)
        self.click("Back")
        self.wait_for(WebViewTests.LINK)
