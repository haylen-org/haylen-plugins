# 🧭 Push Notifications — plugin guide

This folder is the Push Notifications plugin of Haylen: the subscription of the device to the push service of its system, the messages of the server of the app and the taps on their notifications, with one Lua API on every platform. This file is binding for every change of the plugin.

## Rules

- The plugin follows the `AGENTS.md` of the Haylen repository and the plugin format of its `docs/platform/plugins.md`, with the writing, comment, naming and clean code standards of both.
- It speaks to the push service of each system: APNs on Apple platforms, Firebase Cloud Messaging on Android, the Push API with VAPID on the web and WNS on Windows. The one third-party library is Firebase Cloud Messaging of the Android module, at the version of the Firebase BoM of the plugin `firebase`, and the plugin never depends on another Firebase plugin.
- A subscription is `{service, token}` with the fields that only its service needs, and a message `{title, body, data, silent}`, with the same words on every platform. A platform that lacks a part of it is a gap that `README.md` states with its reason.
- The token of Android is the Firebase installation ID, which a server addresses in `fid`, since Google deprecates the registration tokens.
- The event `subscribed` comes at every start of a subscribed app, so the app always hands its server the current token. The events are retained.
- The plugin owns no permission. The plugin `local-notifications` owns `notifications` and the delegate of the notification center, whose `NotificationsDelegate` the Swift class adopts, and it answers there only for notifications with a push trigger. Its Apple part leaves the notification center out on tvOS, where `local-notifications` has no native part.
- The plugin names the role `pushNotifications` in a `systemRole` contribution, so an app takes one plugin for its push messages.
- No key, secret or real project enters the repository. The `vapidKey` of the sample is the base point of the curve P-256, which belongs to no server, and its `google-services.json` names no real project.
- Every change updates `README.md`, which documents the complete Lua API, the setup of each platform, what each platform answers and how a server sends, and the sample in `sample/`.

## Verify

- Lua: `luac -p source/init.lua sample/source/main.lua`.
- Web: `node --check` of `web/*.js` and `sample/ui-tests/web/*.mjs`, and `haylen app test sample --target web`.
- Apple: `swiftc -typecheck` of `apple/*.swift` with `../local-notifications/apple/*.swift` and `../system-permissions/apple/*.swift` for iOS, Mac Catalyst, visionOS and macOS, and without `local-notifications` for tvOS, and a payload that `xcrun simctl push` hands the sample on the iOS simulator.
- Android: a compile of the module with warnings as errors, and `haylen app build sample --target android`.
- Windows: a build of `engine/` against the desktop SDK with MSVC and `/W4 /WX`, and `subscribeAsync` in the desktop player, which answers `unsupported` with `data.missing`.
- Real delivery needs the account of a developer on each service and stays an open check: a device signed with the Push Notifications capability, a Firebase project, a server with a VAPID key pair and an app of the Microsoft Store.
