# 🧭 Audio SOFA — plugin guide

This folder is the Audio SOFA plugin of Haylen: the asset type `audio-sofa.hrtfSet`, which loads the responses of the ears of a head from the `.sofa` files of the content, and the hand-over of a set to the binaural voices of the mixer, with the Lua API in `source/` and the engine part in `engine/`, a plugin of the plugin contract of the engine in C++ that runs on every platform. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The engine part reaches the engine only through the services of the plugin contract: it adds its asset type to `haylen.assets.Types`, the type of its values to `haylen.core.Types`, reads the files through the readers of the package and `haylen.platform.DataViews` and gives a set to `haylen.audio.Mixer`. It has no method of the bridge.
- The engine part reads SOFA files with libmysofa alone and inflates through the zlib that its project builds with `Z_PREFIX`, both pinned in `engine/CMakeLists.txt` to their latest release with the SHA-256 of the archive. A newer release is adopted as soon as it exists, with its license texts in `licenses/`, and the project compiles only the sources that the plugin calls.
- Every file is hostile. The part reads at most `PackageFile::kMaxSize` bytes, checks the file with `mysofa_check` and the count of its values against its dimensions, which the library reads apart, refuses another count of receivers, a delay outside the range of the samples and a set larger than `HrtfSet::kMaxSamples`, and every failure is a sentence that names the file and says what to do, which the load of the asset raises.
- The Lua API of `source/init.lua` is the same on every platform.
- Every change updates `README.md`, which documents the complete Lua API, the setup and the errors, and the sample in `sample/`, which shows every call.

## Verify

- Lua: `luac -p source/init.lua sample/source/main.lua`.
- The engine part: `haylen plugin test path/to/audio-sofa` runs the tests of `tests/`, whose files `tests/tools/make-files.py` writes. A new check of a file brings a test with the sentence that the app gets.
- Desktop: a build of `engine/` against the desktop SDK of the engine with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror` on macOS and Linux and with MSVC and `/W4 /WX` on Windows, and with the SDK of each other target through `haylen app build sample --target <target>`.
- The file of the sample: `uv run --no-project --with netCDF4 --with numpy python tools/make-head.py` from `sample/` writes the same `content/heads/sphere.sofa`.
- The sample: `haylen app run sample` and `haylen app verify sample` on this machine, and with `--target` on the iOS simulator, the Android emulator and the web. Only headphones let a person hear the head, and the UI tests of the sample are not needed, since the plugin answers no system and its loads run in the engine part on every platform alike.
