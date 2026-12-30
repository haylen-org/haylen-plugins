import html
import json
import os
import pathlib
import platform
import shutil
import sys
from typing import ClassVar


class Extension:
    """The tool extensions of the plugin of Epic Online Services: the build step `epicOnlineServicesFiles`, which puts the library of the SDK next to the executable of a Windows or Linux app and next to the engine part that the desktop player loads, while the Xcode project of an Apple app takes it through a build phase of its own, and the preparation step `epicOnlineServicesLoginScheme` of Android, which gives the Android project the scheme of the links that bring the sign-in through the account portal back to the app."""

    LIBRARIES = (
        ("windows", "EOSSDK-Win64-Shipping.dll"),
        ("linux-arm64", "libEOSSDK-LinuxArm64-Shipping.so"),
        ("linux", "libEOSSDK-Linux-Shipping.so"),
        ("macos", "libEOSSDK-Mac-Shipping.dylib"),
    )
    SYSTEMS: ClassVar[dict[str, str]] = {"Darwin": "macos", "Windows": "windows", "Linux": "linux"}
    DOWNLOAD = "https://dev.epicgames.com/portal"
    # The Android library of the SDK declares the activity that receives the end of the sign-in through the account portal, whose link scheme is this string resource of the app.
    LOGIN_SCHEME = """<?xml version="1.0" encoding="utf-8"?>
<!-- The plugin "epic-online-services" of Haylen writes this file from the parameter "clientId" in every preparation of the project. -->
<resources>
    <string name="eos_login_protocol_scheme" translatable="false">{scheme}</string>
</resources>
"""

    @staticmethod
    def main() -> None:
        start = json.loads(sys.stdin.readline())
        try:
            if start["kind"] == "preparationStep":
                Extension.write_login_scheme(start)
            else:
                Extension.place(start)
        except (OSError, ValueError) as failure:
            Extension.write({"message": "failure", "text": str(failure)})
            return
        Extension.write({"message": "result", "result": {}})

    @staticmethod
    def place(start: dict) -> None:
        libraries = start["request"].get("libraries")
        if libraries is None:
            return

        name = Extension.library(Extension.system(start["target"]))
        sdk = os.environ.get("EOS_SDK_DIR", "")
        source = pathlib.Path(sdk) / "Bin" / name
        if not sdk or not source.is_file():
            raise ValueError(
                f'The plugin of Epic Online Services needs the SDK of Epic Online Services. Download it from the Developer Portal of Epic at {Extension.DOWNLOAD}, unpack it and set the environment variable "EOS_SDK_DIR" to its folder "SDK".'
            )
        shutil.copy2(source, pathlib.Path(libraries) / name)
        Extension.write({"message": "log", "level": "info", "text": f"Placed the library {name} of Epic Online Services next to the app."})

    @staticmethod
    def write_login_scheme(start: dict) -> None:
        """Writes the scheme `eos.<client id>` into the module of the plugin in the Android project, in lowercase letters, since Android matches the schemes of links by their case and the SDK opens the app with the lowercase one."""
        client = start["parameters"].get("clientId", "")
        if not client:
            raise ValueError('The parameter "clientId" of the plugin "epic-online-services" is empty. Give it the value that the Developer Portal of Epic shows in "haylen.json".')
        scheme = f"eos.{client.lower()}"
        values = pathlib.Path(start["request"]["project"]) / "plugins" / "epic-online-services" / "src" / "main" / "res" / "values"
        values.mkdir(parents=True, exist_ok=True)
        (values / "eos_login.xml").write_text(Extension.LOGIN_SCHEME.format(scheme=html.escape(scheme)), encoding="utf-8")
        Extension.write({"message": "log", "level": "info", "text": f'Gave the Android project the link scheme "{scheme}" of the sign-in through the account portal of Epic.'})

    @staticmethod
    def system(target: str) -> str:
        """The system and the processor that a target runs on, such as `windows` or `linux-arm64`. The desktop player runs on this machine, and a Linux app builds on a machine of its own processor, since the target `linux` names no processor."""
        system = Extension.SYSTEMS[platform.system()] if target == "player" else target
        return f"{system}-arm64" if system == "linux" and platform.machine() == "aarch64" else system

    @staticmethod
    def library(target: str) -> str:
        """The name of the library of the SDK for a target, such as `EOSSDK-Win64-Shipping.dll`."""
        for prefix, name in Extension.LIBRARIES:
            if target.startswith(prefix):
                return name
        raise ValueError(f'The build step of the plugin "epic-online-services" runs only for the desktops, not for the target "{target}".')

    @staticmethod
    def write(message: dict) -> None:
        print(json.dumps(message), flush=True)


if __name__ == "__main__":
    Extension.main()
