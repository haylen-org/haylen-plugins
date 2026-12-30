import json
import os
import pathlib
import platform
import shutil
import sys
from typing import ClassVar


class Extension:
    """The build step of the Steam plugin, which puts the Steam API library of the Steamworks SDK next to the executable of a Windows or Linux app and next to the engine part that the desktop player loads. The Xcode project of a macOS app takes it through a build phase of its own."""

    LIBRARIES = (
        ("windows", "win64", "steam_api64.dll"),
        ("linux-arm64", "linuxarm64", "libsteam_api.so"),
        ("linux", "linux64", "libsteam_api.so"),
        ("macos", "osx", "libsteam_api.dylib"),
    )
    SYSTEMS: ClassVar[dict[str, str]] = {"Darwin": "macos", "Windows": "windows", "Linux": "linux"}
    DOWNLOAD = "https://partner.steamgames.com/downloads/list"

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
        libraries = start["request"].get("libraries")
        if libraries is None:
            return

        folder, name = Extension.library(Extension.system(start["target"]))
        sdk = os.environ.get("STEAMWORKS_SDK_DIR", "")
        source = pathlib.Path(sdk) / "redistributable_bin" / folder / name
        if not sdk or not source.is_file():
            raise ValueError(f'The Steam plugin needs the Steamworks SDK. Download it from {Extension.DOWNLOAD}, unpack it and set the environment variable "STEAMWORKS_SDK_DIR" to its folder "sdk".')
        shutil.copy2(source, pathlib.Path(libraries) / name)
        Extension.write({"message": "log", "level": "info", "text": f"Placed the Steam API library {name} next to the app."})

    @staticmethod
    def system(target: str) -> str:
        """The system and the processor that a target runs on, such as `windows` or `linux-arm64`. The desktop player runs on this machine, and a Linux app builds on a machine of its own processor, since the target `linux` names no processor."""
        system = Extension.SYSTEMS[platform.system()] if target == "player" else target
        return f"{system}-arm64" if system == "linux" and platform.machine() == "aarch64" else system

    @staticmethod
    def library(target: str) -> tuple[str, str]:
        """The folder of the SDK and the name of the Steam API library of a target, such as `win64` and `steam_api64.dll`."""
        for prefix, folder, name in Extension.LIBRARIES:
            if target.startswith(prefix):
                return folder, name
        raise ValueError(f'Steam runs no apps on the target "{target}". Build the profile of Steam for Windows, Linux or macOS.')

    @staticmethod
    def write(message: dict) -> None:
        print(json.dumps(message), flush=True)


if __name__ == "__main__":
    Extension.main()
