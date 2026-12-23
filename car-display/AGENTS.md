# 🧭 Car Display — plugin guide

This folder is the Car Display plugin of Haylen: the templates of the car display that the app describes as Lua tables, shown through the CarPlay framework on iOS and the Car App Library of AndroidX on Android Auto and Android Automotive OS, the map of a navigation app as displays of the engine, and the connection, the driving state and the limits of the car, with Swift in `apple/` and a Kotlin library module in `android/`. The plugin owns no permission. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- It uses the APIs of each platform, the CarPlay framework on iOS and the Car App Library of AndroidX with the car library of Android Automotive OS on Android, and the Car App Library is its one library beyond the platforms, pinned to its latest stable release.
- The Lua API of `source/init.lua` is the same on every platform. The module `source/templates.lua` checks every template, the templates that the category of the app allows on the platform that runs and the depth of the category, with the sentences that the README lists, so the native parts only build what the module checked.
- CarPlay raises an exception for a change of its templates that fails while nothing hears the failure, so every such call hands it a completion, which answers the promise of the app or logs the reason. A refused change is undone in the descriptions and the built templates of the plugin, only while nothing else changed them and the car still shows what the change removed.
- The native parts read a description once at the bridge, `CarDisplayTemplate` on both platforms, and keep the descriptions for the process, so a car that connects later, or again, shows them at once, and a template that the car shows again builds without a failure.
- The category on each platform is the identifier of that platform, which the parameters `carPlayEntitlement` and `androidCategory` name, and every contribution of a car app on Android, the manifest and the use `template` of `android.automotiveUses`, holds under the condition that `androidCategory` has a value, so an app without it declares nothing.
- The map of a navigation app is a display of the engine on every scene of CarPlay and on the surface of the Car App Library, which holds the engine while it shows, and the app draws every control of the system through the images of the templates.
- The Kotlin compiles without warnings. The one deprecated call that stays is the pair `registerListener` and `currentCarUxRestrictions` of `CarUxRestrictionsManager` in `CarDisplayDriving`, since the calls that take a context come only with version 37.2 of the Android SDK, below whose check the pair runs.
- Every change updates `README.md`, which documents the complete Lua API, the templates of each category, the setup of each platform and what each platform answers, and the sample in `sample/`, whose build profiles show an app of each category with its map and every template that the category allows, and which logs every event.

## Verify

- Lua: `luac -p source/*.lua sample/source/main.lua`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with the Swift helpers and the plugin headers of the engine, for the SDK of the iOS simulator.
- Android: a compile of the Kotlin and the lint of the module against the `haylen-plugin-api` library of the engine.
- The sample: `haylen app run sample` with `--target` on the iOS simulator and the Android emulator, with the CarPlay display of the Simulator app, the Desktop Head Unit of Android Auto and an emulator of Android Automotive OS, and its UI tests with `haylen app test sample`: `CarDisplayTests` on both, `CarPlayTests` with the CarPlay display and `CarTemplatesTests` on the emulator of Android Automotive OS, the last two once for each profile of the sample.
