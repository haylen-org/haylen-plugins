import json
import os
import pathlib
import shutil
import sys


class Extension:
    """The build step of the plugin of Epic Online Services on Windows and Linux, which puts the library of the SDK next to the executable of the app and writes the settings of the product that the engine part reads as the app starts."""

    LIBRARIES = (
        ("windows", "EOSSDK-Win64-Shipping.dll"),
        ("linux-arm64", "libEOSSDK-LinuxArm64-Shipping.so"),
        ("linux", "libEOSSDK-Linux-Shipping.so"),
    )
    SETTINGS = ("productName", "productId", "sandboxId", "deploymentId", "clientId", "clientSecret")
    DOWNLOAD = "https://dev.epicgames.com/portal"

    @staticmethod
    def main() -> None:
        start = json.loads(sys.stdin.readline())
        try:
            Extension.place(start)
        except (OSError, ValueError) as failure:
            Extension.write({"message": "failure", "text": str(failure)})
            return
        Extension.write({"message": "result", "result": {}})

    @staticmethod
    def place(start: dict) -> None:
        product = pathlib.Path(start["request"]["product"])
        name = Extension.library(start["target"])
        sdk = os.environ.get("EOS_SDK_DIR", "")
        source = pathlib.Path(sdk) / "Bin" / name
        if not sdk or not source.is_file():
            raise ValueError(
                f'The plugin of Epic Online Services needs the SDK of Epic Online Services. Download it from the Developer Portal of Epic at {Extension.DOWNLOAD}, unpack it and set the environment variable "EOS_SDK_DIR" to its folder "SDK".'
            )
        parameters = start["parameters"]
        settings = {key: parameters.get(key, "") for key in Extension.SETTINGS}
        for key, value in settings.items():
            if not value:
                raise ValueError(f'The parameter "{key}" of the plugin "eos" is empty. Give it the value that the Developer Portal of Epic shows in "haylen.json".')
        shutil.copy2(source, product / name)
        (product / "haylen-eos.json").write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
        Extension.write({"message": "log", "level": "info", "text": f"Placed the library {name} of Epic Online Services and the settings of the product next to the app."})

    @staticmethod
    def library(target: str) -> str:
        """The name of the library of the SDK for a target, such as `EOSSDK-Win64-Shipping.dll`."""
        for prefix, name in Extension.LIBRARIES:
            if target.startswith(prefix):
                return name
        raise ValueError(f'The build step of the plugin "eos" runs only for Windows and Linux, not for the target "{target}".')

    @staticmethod
    def write(message: dict) -> None:
        print(json.dumps(message), flush=True)


if __name__ == "__main__":
    Extension.main()
