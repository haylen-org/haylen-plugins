# 🧭 Watch Companion — plugin guide

This folder is the Watch Companion plugin of Haylen: the watch app that ships with the app of the phone, a SwiftUI app with WidgetKit complications in `watch/` and a Compose app with a tile and complications in `wear/`, which run without the engine, the screens and the summary that the app sends them, and the actions of the watch that reach the app, with Swift in `apple/` and a Kotlin library module in `android/`. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- It uses the APIs of each platform, WatchConnectivity, SwiftUI and WidgetKit on Apple platforms and the Data Layer of Google Play services with the Compose, tiles, protolayout and complications libraries of AndroidX for Wear OS on Android, each pinned to its latest stable release.
- The Lua API of `source/init.lua` is the same on every platform. The module `source/screens.lua` checks every screen, item and summary with the sentences that the README lists, so the native parts and the watch apps only decode what the module checked.
- The watch keeps the last screens and summary it got, the application context on watchOS and the data items on Wear OS, so it shows them while the phone is away, and an action of a watch that does not reach the phone waits on the watch and reaches the app later with the flag `queued`.
- An action holds the engine of the phone until the app answers it or 20 seconds pass, on both platforms, so an action that wakes the app always gets an answer or a sentence that says it got none.
- The screens and the summary cross between the phone and the watch as the JSON of the module, with the images beside it as bytes, and the two watch apps read the same fields, so a kind or a field joins `screens.lua`, both phone parts and both watch apps in one change.
- Every change updates `README.md`, which documents the complete Lua API, the kinds of the screens, the complications and the tile, the setup of each platform and what each platform answers, and the sample in `sample/`, which shows a run tracker with its watch app and logs every action.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers and the plugin headers of the engine for the SDK of the iOS simulator, and of `watch/app/*.swift` and `watch/widgets/*.swift`, each with `-parse-as-library`, for the SDK of the watchOS simulator.
- Android: a compile of the Kotlin and the lint of the modules `android/` against the `haylen-plugin-api` library of the engine and `wear/` as the companion app of the generated project.
- Android dependencies: the files `android/verification-metadata.xml` and `wear/verification-metadata.xml` list the hashes of what the module of the phone and the Wear OS app download, and change with every update of a library.
- The sample: `haylen app run sample` with `--target` on the iOS simulator with a paired watch simulator and on the Android emulator with a paired Wear OS emulator, and its UI tests with `haylen app test sample --target ios-simulator` and `--target android`.
