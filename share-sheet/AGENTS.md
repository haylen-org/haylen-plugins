# 🧭 Share Sheet — plugin guide

This folder is the Share Sheet plugin of Haylen: the share sheet of the system for a text, a url and files, which answers whether the person shared or closed it. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- It uses the APIs of each platform alone, `UIActivityViewController` and `NSSharingServicePicker` on Apple platforms and in the macOS desktop player, the chooser of `ACTION_SEND` with a `FileProvider` of its own on Android, the share UI of `IDataTransferManagerInterop` on Windows and the Web Share API on the web, and never a third-party library.
- The Lua API of `source/init.lua` is the same on every platform. A platform that cannot serve a call fails it with a code and a sentence that says why, and a platform without the plugin is a gap that `README.md` states with its reason.
- The engine part in `engine/` is a plugin of the plugin contract of the engine in C++20, with Objective-C++ for AppKit on macOS and C++/WinRT on Windows. Every system reads the share with `ShareRequest` and answers through `ShareSheetBridge`, which parse and write the JSON with nlohmann/json of the SDK, and the C of the contract stays at the entry `haylen_plugin_share_sheet`, which `ShareSheetEngine` fills, and at the handler, which forwards to `ShareSheetPlugin`, which starts and ends with its engine and ends the sheet that shows, its cover and its answer with it. It reads the window of the app through the service `haylen.platform.NativeHandles` and covers the app while the sheet shows through `haylen.platform.Covers`, an optional service, since an embedded app has none and answers `unsupported`.
- Files cross the bridge as bytes, which each native part writes into a folder of its own that it empties before every share.
- The sheet covers the app while it shows, and its anchor arrives in fractions of the window, which the Lua API computes from a rectangle in design units.
- Every change updates `README.md`, which documents the complete Lua API, the setup of each platform and what each platform answers, and the sample in `sample/`, which shows every kind of share.

## Verify

- Lua: `luac -p source/init.lua sample/source/main.lua`.
- Web: `node --check web/share-sheet.js`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers and the plugin headers of the engine, for the SDKs of iOS, Mac Catalyst, visionOS and macOS, and a build of `engine/` against the installed desktop SDK of the engine with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`.
- Windows: a build of `engine/` against the desktop SDK of the engine with MSVC and `/W4 /WX`, and a test host that loads the engine part through the plugin contract and calls `shareSheet.shareAsync` over a window of its own.
- Android: a compile of the Kotlin and the lint of the module against the `haylen-plugins` library of the engine.
- The sample: `haylen app run sample` and `haylen app verify sample` on each target of the platforms that the plugin declares, such as the player of this Mac, `--target ios-simulator`, `android`, `web` and `windows`, where each kind of share opens the sheet and answers.
- The UI tests of `sample/ui-tests/apple`: `haylen app test sample --target ios-simulator` on an iPhone and an iPad simulator, which complete and close the sheet.
- The UI tests of `sample/ui-tests/android`: `haylen app test sample --target android` on the emulator, which close the chooser.
