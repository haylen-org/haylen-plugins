# 🧭 Steam — plugin guide

This folder is the Steam plugin of Haylen: Steamworks on macOS, Windows and Linux, with the module of the Lua API in `source/`, an engine part in `engine/` of the process scope, whose entry is `haylen_plugin_steam_process`, that loads the Steam API library at run time and adds the transport, the matchmaker and the authenticator of `haylen.net`, its tests in `tests/`, and a tool extension in `tooling/` that places the Steam API library next to the executable of Windows and Linux builds. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The Steamworks SDK comes from the folder that the environment variable `STEAMWORKS_SDK_DIR` names, never from `haylen.json` or a file of the repository, and every build that lacks it stops with a sentence that names the variable and where to download the SDK. The repository holds no file of the SDK.
- The engine part loads the Steam API library at run time and never links it, so an app runs where Steam is missing and every call then answers `unsupported` with the reason. It reaches the engine only through the services of the plugin contract, the data views included, so it builds as a closed plugin too.
- The engine part reads the app id from the parameter `appId` through the service `haylen.core.PluginParameters` as the process starts, before any package opens.
- Every callback and call result of Steam runs through the manual dispatch in the stage `haylen.stage.platform`, on the frame thread, and every answer of the bridge reaches Lua on the frame thread.
- The module checks every option, name and value with the sentences that the README lists, so the engine part only applies what the module checked.
- Matches go through `haylen.net` alone: the transport `steam.Network`, the matchmaker `steam.Lobbies` and the authenticator `steam.Account`, so the code of a match runs on every transport.
- Every change updates `README.md`, which documents the complete Lua API, the setup and what each platform does, and the sample in `sample/`.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Engine part: `clang-format --dry-run --Werror` of `engine/`, a syntax check of every source with the headers of the engine and of the SDK, and a build of the app on macOS, on Windows with MSVC and on Linux with Clang against the SDK of `STEAMWORKS_SDK_DIR`.
- Engine part tests: `haylen plugin test steam` with `STEAMWORKS_SDK_DIR` set.
- Tool extension: `uv run ruff check` and `uv run ruff format --check` in `tooling/`.
- The sample: `haylen app run sample` with `--target` on macOS, Windows and Linux with Steam running, where it runs as the example app `480`.
