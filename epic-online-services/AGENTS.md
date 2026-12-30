# 🧭 Epic Online Services — plugin guide

This folder is the plugin of Epic Online Services of Haylen: the services of Epic for games on Windows, macOS, Linux, iOS and Android, with the module of the Lua API in `source/`, an engine part in `engine/` of the process scope, whose entry is `haylen_plugin_epic_online_services_process`, that loads the library of the SDK at run time and adds the transport, the matchmaker and the authenticator of `haylen.net`, its tests in `tests/`, the Android module in `android/` that loads the SDK on Android, hands it the first activity and names the folders of the app for the engine part, and a tool extension in `tooling/` that places the library of the SDK next to the executable of Windows and Linux builds and writes the link scheme of the sign-in into the Android project. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The SDK of Epic Online Services comes from the folder that the environment variable `EOS_SDK_DIR` names, never from `haylen.json` or a file of the repository, and every build that lacks it stops with a sentence that names the variable and the Developer Portal of Epic. The repository holds no file of the SDK.
- The engine part loads the library of the SDK at run time and never links it, so an app runs where the SDK is missing and every call then answers `unsupported` with the reason. It reaches the engine only through the services of the plugin contract, so it builds as a closed plugin too.
- The engine part reads the settings of the product from the parameters of the plugin through the service `haylen.core.PluginParameters` as the process starts, before any package opens, on every platform. The secret of the client is a secret parameter whose `engine` is `true`, so it comes from the environment variable of the build that `haylen.json` names as `$ENV{NAME}`, or from `EOS_CLIENT_SECRET`, and never stands in `haylen.json`.
- The SDK starts once in the process, as the process starts on the desktops and iOS and with the first engine on Android, where the Android part hands it the first activity before, and its platform lives until the process stops, since the SDK never starts again in the same process. Every call of the SDK completes in the tick of the stage `haylen.stage.platform`, on the frame thread, and each part waits for its calls in a group that it forgets as it ends and removes its notifications before it goes.
- The module checks every option, name and value with the sentences that the README lists, so the engine part only applies what the module checked.
- Matches go through `haylen.net` alone: the transport `epic-online-services.Network`, the matchmaker `epic-online-services.Lobbies` and the authenticator `epic-online-services.Account`, so the code of a match runs on every transport.
- Every change updates `README.md`, which documents the complete Lua API, the setup and what each platform does, and the sample in `sample/`.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Engine part: `clang-format --dry-run --Werror` of `engine/`, a syntax check of every source with the headers of the engine and of the SDK, and a build of the app on macOS, iOS, Android, on Windows with MSVC and on Linux with Clang against the SDK of `EOS_SDK_DIR`.
- Engine part tests: `haylen plugin test epic-online-services` with `EOS_SDK_DIR` set.
- Android module: a build of the app for Android, whose `verification-metadata.xml` Gradle writes with `--write-verification-metadata sha256`.
- Tool extension: `uv run ruff check` and `uv run ruff format --check` in `tooling/`.
- The sample: `haylen app run sample` with `--target` on each platform, with the parameters of a product of the Developer Portal in its `haylen.json` and the secret of its client in `EOS_CLIENT_SECRET`.
