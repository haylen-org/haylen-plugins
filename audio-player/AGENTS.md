# 🧭 Audio Player — plugin guide

This folder is the Audio Player plugin of Haylen: one queue of items for the whole app, which remote items and files of the app play through the player of the platform and sounds of the package through the mixer of the app, the now-playing controls of the system with their commands, the media library that cars, watches and the assistant browse, and the declarations that keep the app playing in the background, with Swift in `apple/`, a Kotlin library module in `android/`, an ES module in `web/` and the engine part in `engine/` for Windows and Linux, a plugin of the plugin contract of the engine in C++. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- It uses the APIs of each platform, `AVQueuePlayer` with the info center and the remote commands of MediaPlayer on Apple platforms, ExoPlayer and the `MediaLibraryService` of Media3 on Android, `Audio` elements with the Media Session API on the web, `MediaPlayer` with the system media transport controls of the Windows Runtime and the MPRIS interface through GDBus on Linux, and Media3 is its one library beyond the platforms, pinned to its latest stable release.
- The Lua API of `source/init.lua` is the same on every platform. It checks every argument in Lua with the sentences that its README lists, keeps the queue, the state and the library in Lua, and counts indexes from 1, while the native API counts them from 0.
- One queue holds the items of one player, the player of the platform or the mixer, as `source/items.lua` decides by the media of each item and the capabilities of the platform, and a queue that needs both fails with a sentence.
- The player of the platform belongs to the process, so the Lua module asks the native part with `attach` what plays as the app starts, such as a queue that a car started before the app ran.
- The engine owns the audio focus: the module holds a `playback` session request of `haylen.audio` while the queue plays, ExoPlayer leaves the focus alone, and the module pauses the player of the platform on `audioInterrupted` and plays it again on `audioResumed`.
- While the mixer plays the queue, the module shows it in the controls with `showMixer` and plays the commands of the controls itself, and while the player of the platform plays, the native part plays them. Every command reaches the app as the event `command`.
- The library is Lua: the native part of Android keeps a copy of the folders it served, asks the module for what it lacks with `libraryRequested` and waits `libraryWait` seconds for an answer.
- Every change updates `README.md`, which documents the complete Lua API, the setup of each platform and what each platform answers, and the sample in `sample/`, which plays a queue in the controls, lists it in the library and logs every event and command.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Web: `node --check web/audio-player.js`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers and the plugin headers of the engine, for the SDKs of iOS, Mac Catalyst, tvOS, visionOS and macOS.
- Android: a compile of the Kotlin and the lint of the module against the `haylen-plugin-api` library of the engine.
- Windows and Linux: `clang-format --dry-run --Werror` of `engine/`, and a build of `engine/` against the desktop SDK of the engine with MSVC and `/W4 /WX` on Windows and with Clang and the warnings of the engine on Linux. The engine part reads and writes its JSON with nlohmann/json, which the target `haylen::native` of the SDK gives it, and never by hand.
- The sample: `haylen app run sample` with `--target` on macOS, the iOS simulator, the Android emulator, the web, Windows and Linux, and its UI tests with `haylen app test sample --target ios-simulator` and `--target android`. Android Auto runs on the Desktop Head Unit and Wear OS on its emulator, and the lock screen of a physical iPhone and the media keys of a keyboard show the commands that the simulators cannot send.
