from haylen_ui_test_case import HaylenUiTestCase


class SystemDialogsTests(HaylenUiTestCase):
    """The message of the system shows over the window of the app, which owns it, and the button that the person presses reaches the app."""

    def test_a_message_answers_the_button_the_person_pressed(self) -> None:
        self.click("Show a message")
        self.click("Discard")
        self.wait_for("The person pressed button 2.")
