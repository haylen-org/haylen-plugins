import json
import os
import pathlib
import shutil
import sys


class Extension:
    """The build step of the Steam plugin on Windows and Linux, which puts the Steam API library of the Steamworks SDK next to the executable of the app and writes the Steam app id that the engine part reads to start the app again through Steam."""

    LIBRARIES = (
        ("windows", "win64", "steam_api64.dll"),
        ("linux-arm64", "linuxarm64", "libsteam_api.so"),
        ("linux", "linux64", "libsteam_api.so"),
    )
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
        product = pathlib.Path(start["request"]["product"])
        folder, name = Extension.library(start["target"])
        sdk = os.environ.get("STEAMWORKS_SDK_DIR", "")
        source = pathlib.Path(sdk) / "redistributable_bin" / folder / name
        if not sdk or not source.is_file():
            raise ValueError(f'The Steam plugin needs the Steamworks SDK. Download it from {Extension.DOWNLOAD}, unpack it and set the environment variable "STEAMWORKS_SDK_DIR" to its folder "sdk".')
        app = start["parameters"]["appId"]
        if not app.isdigit():
            raise ValueError(f'The parameter "appId" of the plugin "steam" is the Steam app id in digits, such as "480", not "{app}".')
        shutil.copy2(source, product / name)
        (product / "haylen-steam.json").write_text(json.dumps({"appId": int(app)}) + "\n", encoding="utf-8")
        Extension.write({"message": "log", "level": "info", "text": f"Placed the Steam API library {name} next to the app."})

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
