# 🧭 System Dialogs — plugin guide

This plugin gives Haylen apps the native dialogs of the system: messages with up to three buttons, and the pickers of files to open, of a place to save data, of a folder and of photos. It follows the `AGENTS.md` of the Haylen repository and the plugin format that `docs/platform/plugins.md` of that repository describes, and this file only adds what is particular to it.

## Rules

- The Lua API of `source/` is the same on every platform. It checks every option with the messages that `README.md` lists, and the native parts trust what it sends.
- Every platform answers the five methods `systemDialogs.messageAsync`, `systemDialogs.openFilesAsync`, `systemDialogs.saveFileAsync`, `systemDialogs.openFolderAsync` and `systemDialogs.openPhotosAsync` with the JSON of the native API in `README.md`. A dialog that a platform lacks fails with the code `unsupported` and a sentence that says why, and `README.md` states the gap.
- The plugin uses the APIs of each platform alone: UIKit, AppKit and PhotosUI on Apple platforms, the Activity Result API and AppCompat on Android, the elements and pickers of the browser on the web, the shell and the Common Controls on Windows and GTK 3, loaded at run time, on Linux. It owns no permission, since every picker of the system hands over only what the person picks.
- A dialog never blocks the app. A cancel or a timeout of the app closes the dialog where the platform can, and the dialog that closes answers nothing.
- Picked files that have no readable path are copied into the folders that `README.md` lists. On Android and the web, folder picks preserve the selected relative hierarchy within explicit entry and size bounds. The plugin empties the copies when it starts.
- The engine part in `engine/` is a plugin of the plugin contract of the engine. It reads each request with `DialogsRequest` and answers through `SystemDialogsBridge` on every system, both with nlohmann/json of the SDK, and hands the request to `MacosDialogs`, `WindowsDialogs` or `LinuxDialogs`. The C of the contract stays at the entry `haylen_plugin_system_dialogs`, which `SystemDialogsEngine` fills, and at the handlers, which forward to `SystemDialogsPlugin`, which starts and ends with its engine and closes its dialogs as it ends.
- Every change updates `README.md` and the sample in the same change.

## Layout

```text
plugin.json   The manifest.
source/       The Lua API: init.lua, and picked-files.lua, the picks of the web, whose promise writes the picked bytes into the storage before it resolves.
apple/        Swift for iOS, iPadOS, Mac Catalyst, visionOS, tvOS and the macOS app.
android/      The Kotlin library module.
web/          The ES module of the page.
engine/       The engine part in C++20, a plugin of the plugin contract: the requests and answers that every system shares, and the dialogs of each system, Objective-C++ on macOS for the desktop player, the shell on Windows and GTK 3 on Linux.
sample/       A Lua app that references the plugin with "path": ".." and shows every call.
```

## Verify

- Lua: `luac -p source/*.lua sample/source/*.lua`.
- Web: `node --check web/system-dialogs.js`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers of `engine/platform/apple/swift/`, the bridging header `HaylenBridging.h` of the Apple template and the headers of the engine and of the data view of Varn from the SDK that `haylen engine` builds, for the iOS, macOS, tvOS, visionOS and Mac Catalyst SDKs.
- Android: a Gradle build of `android/` against the `haylen-plugins` library of the engine.
- Desktops: a build of `engine/` against the installed desktop SDK of the engine with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror` on macOS and Linux, and with MSVC and `/W4 /WX` on Windows.
- Every platform: `haylen app run sample --target <target>` and `haylen app verify sample --target <target>`, then press every button of the sample with the mouse, touch, the keyboard, a gamepad and a TV remote where the platform has them.
- The UI tests of `sample/ui-tests/apple`: `haylen app test sample --target ios-simulator` on an iPhone and an iPad simulator, which answer a message and pick a file and a photo. A run leaves `system-dialogs-report.json` in the files of the simulator, which the check then deletes.
- The UI tests of `sample/ui-tests/android` and `sample/ui-tests/web`: `haylen app test sample` with `--target android` and `web`, which answer a message and pick a file.
- The UI test of `sample/ui-tests/windows`: `haylen app test sample --target windows` on a Windows machine, which answers a message.
