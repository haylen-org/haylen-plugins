# 🧭 Motion Sensors — plugin guide

The Motion Sensors plugin reads the accelerometer, the gyroscope and the attitude of the device and owns the permission `motion`: Swift in `apple/`, a Kotlin library module in `android/`, an ES module in `web/`, and in `engine/` the engine part for the desktop player of macOS, Windows and Linux, a plugin of the plugin contract of the engine in C++, whose `MotionSensorsEngine` fills the entry `haylen_plugin_motion_sensors`, whose `MotionSensorsPlugin` answers the methods with nlohmann/json and whose `MotionDevice` runs the sensors of Windows, or answers that macOS and Linux give apps none. Its Lua API lives in `source/init.lua`, and `README.md` documents it with what each platform answers.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`. Code, comments and docs are written in English, comments are rare complete sentences, and nothing names another engine or a company beyond the platforms.
- It uses the APIs of each platform alone, never a third-party library.
- The Lua API is the same on every platform, with the axes and units of its README. A platform without the sensors fails `motionSensors.startAsync` with the code `unsupported` and the exact reason, and answers the permission `motion` with `unsupported`.
- The plugin owns the permission `motion` through the `system-permissions` plugin, which it lists in `dependencies`: `Permission` and `Permissions` of `system-permissions/apple/` on Apple platforms, `com.haylen.plugins.systempermissions` on Android and `Permissions.add` and `Permissions.require` of `haylen-plugin:system-permissions` on the web add it and ask for it in `startAsync` before a sensor runs, and the engine part answers `motion-sensors.permission` and `motion-sensors.requestPermission` itself on the desktops and checks the sensors before a start. The Lua API offers `motionSensors.permissionAsync()` and `motionSensors.requestPermissionAsync()`, which the `system-permissions` plugin answers.
- Readings reach Lua as the batched event `reading`, so Lua receives one list per frame, in the axes of the device in its natural orientation with the quarter turns of the screen, and only `source/init.lua` turns them into the axes of the screen and measures the tilt.
- The native part holds the `watch` call of a session while its sensors run and stops them when the call is given up, so the sensors never outlive the app that started them. Each engine, that of an embedded app included, has an engine part of its own, whose sensors and thread end with it. The sensors stop while the app is in the background, and on Windows, whose engine part reads the window of the app through the service `haylen.platform.NativeHandles`, no readings go out while that window is minimized.
- The motion of gamepads belongs to the engine, as `input.startGamepadMotion`, and never to this plugin.
- Every change updates `README.md`, the Lua API and every native part in the same change, and the sample in `sample/` shows every call.

## Verify

- Run the sample on this machine with `haylen app run sample`, and on the iOS simulator, the Android emulator and the web with `--target`. Simulators have no motion sensors, so only an iPhone, an Android phone and a phone that opens the page move the readings.
- Check the Lua with `luac -p source/init.lua sample/source/main.lua`, the web module with `node --check web/motion-sensors.js` and the Swift with `swiftc -typecheck` against the plugin API of the engine, for iOS, Mac Catalyst, macOS, tvOS and visionOS.
- Compile the Kotlin module against the `haylen` library of the engine.
- Build `engine/` against the installed desktop SDK of the engine with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror` on macOS and Linux, and on Windows with MSVC and `/W4 /WX`, and call its handlers through a host that loads the engine part through the plugin contract. A computer without sensors answers `unsupported`, and only a tablet or a convertible moves the readings.
- The UI tests of `sample/ui-tests`: `haylen app test sample` with `--target ios-simulator`, `android`, and `ios` or `android` with `--device` on a phone at rest, which read the gravity of the Earth from the sensors.
