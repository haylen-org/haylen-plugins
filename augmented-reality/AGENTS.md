# 🧭 Augmented Reality — plugin guide

This folder is the Augmented Reality plugin of Haylen, the runtime of `haylen.xr` for sessions of the mode `immersiveAr` over ARKit on iOS and iPadOS and over ARCore on Android. The engine part in `engine/`, in the namespace `augmented_reality_plugin`, holds what both share, `engine/ios/` what calls ARKit and `engine/android/` what calls ARCore through its C interface, while the Kotlin library module in `android/` holds what ARCore offers to Java alone: whether the device runs it and its install. The module in `source/` holds the few values of the Lua API, and `README.md` documents the sessions with what each platform answers. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment and naming standards of both.
- The sessions keep to the services `haylen.xr.Runtimes`, `haylen.xr.Session` and `haylen.xr.Tracking` of the plugin contract, and the app reaches them through `haylen.xr` alone, so no function of a session belongs to the Lua API of the plugin.
- The class `ArSession` holds the states, the spaces and the hit tests of a session once for both systems. An `ArTracker` follows the device and the room in the world of its system and knows nothing of the spaces, and an `ArPlatform` makes it and answers whether it may run through an `ArInquiry`, which the session polls in each frame.
- Everything of a session runs on the frame thread, in the hook of the stage `haylen.stage.platform` before the one of `haylen.xr`, so the engine reads a frame that the tracker took in the same frame.
- The plugin owns no permission. It depends on `device-camera`, which owns the permission `camera`, and asks for it through AVFoundation on iOS and through `Permissions.state` and `Permissions.request` of `com.haylen.plugins.systempermissions` on Android.
- A feature that a system lacks is left out of the session, or refuses the session that requires it, with the sentence that says why. The class `ArFeatures` decides between two features that a system does not run together, for the one that the app requires. The plugin never imitates a feature, and the README lists what each system lacks.
- ARCore stays at its latest release: the version and the hashes of `engine/CMakeLists.txt`, the dependency of `android/build.gradle.kts` and its `verification-metadata.xml` change together.
- Every change updates `README.md`, both systems and the sample in the same change.

## Verify

- Engine part tests: `haylen plugin test augmented-reality`, which play the session against a fake tracker.
- Engine part: `clang-format --dry-run --Werror` of `engine/` and `tests/`, a syntax check of the shared sources and of `engine/ios/` with the iPhoneOS SDK and of `engine/android/` with the NDK for every ABI against the C header of ARCore, with every warning as an error.
- Android module: a type check of the Kotlin against the plugin API of the engine, `../system-permissions/android/` and the classes of ARCore, and a build of the sample for Android.
- Lua: `luac -p source/init.lua sample/source/*.lua`.
- The sample on a physical iPhone or iPad and on a physical Android phone, with `--target ios` and `--target android` and `--device`, since no simulator runs ARKit and the emulator shows a virtual room alone.
- The UI tests of `sample/ui-tests`: `haylen app test sample` with `--target ios` or `android` and `--device`, which open and close the room.
