# 📣 Push Notifications

The Push Notifications plugin gives [Haylen](https://github.com/haylen-org/haylen) apps push notifications and silent messages through the push service of each system. The app subscribes the device and sends the token that it gets to its own server. The server sends each message to that token, and the app hears the message and the tap on its notification, also the tap that launched it. The Lua API is the same on every platform.

| Platform | Native part | What it uses |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS and the macOS app | `apple/PushNotificationsPlugin.swift` | The Apple Push Notification service, APNs, with the events of the notification center through the `NotificationsDelegate` of the plugin `local-notifications`. |
| Android | The library module in `android/` | Firebase Cloud Messaging, FCM, the push service of devices with Google Play, at the version of the Firebase BoM that `android/build.gradle.kts` pins, and `HaylenLinkActivity` of the `haylen-links` library for the taps. |
| Web | `web/push-notifications.js` and `web/push-notifications-worker.js` | The Push API with a VAPID key, and a script in the service worker of the site. |
| Windows | The engine part of `engine/`, C++ | The Windows Push Notification Services, WNS, through `Windows.Networking.PushNotifications` with C++/WinRT. |

An app takes one plugin for its push messages. An app that lists this plugin and [`firebase-messaging`](../firebase-messaging) stops at its preparation with both named, so remove one of them.

## Installation

The plugin needs the plugins [`local-notifications`](../local-notifications), which owns the permission `notifications` and the delegate of the notification center, and [`system-permissions`](../system-permissions):

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path system-permissions --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path local-notifications --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path push-notifications --reference --app my-app
```

The commands list the plugins in the `plugins` section of the `haylen.json` of the app, where the app gives the parameters of the platforms that it ships to:

```json
{
    "plugins": {
        "push-notifications": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "push-notifications",
            "parameters": {
                "servicesJson": "platform/android/google-services.json",
                "vapidKey": "<the public VAPID key of your server>",
                "windowsScheme": "my-app"
            }
        }
    }
}
```

Without `--reference`, each command copies its plugin into `plugins/<id>/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

| Parameter | Platforms | Type | Default | Meaning |
| --- | --- | --- | --- | --- |
| `apsEnvironment` | iOS, tvOS, visionOS | string | `development` | The environment of APNs, `development` for builds of Xcode and `production` for the App Store and TestFlight, which becomes the entitlement `aps-environment`. |
| `macApsEnvironment` | macOS, Mac Catalyst | string | | The environment of APNs on the Mac, `development` or `production`, which becomes the entitlement `com.apple.developer.aps-environment`. |
| `servicesJson` | Android | file | Required | The `google-services.json` of the Android app in the Firebase project that sends its messages, relative to the app folder. |
| `channelName` | Android | string | `Messages` | The name of the notification channel of the messages, which the person sees in the settings of the app. |
| `vapidKey` | Web | string | Required | The public key of the VAPID key pair of the server, in URL-safe Base64. |
| `windowsScheme` | Windows | string | | The URL scheme that the tap on a notification opens the app with, such as `my-app`. |
| `showInForeground` | All | boolean | `true` | Whether the notification of a message shows while the app is in front, besides reaching the app through the event `received`. |
| `backgroundTask` | iOS, Mac Catalyst, tvOS, visionOS, Android | boolean | `false` | Whether a silent message that arrives in the background starts a [background task](#silent-messages-in-the-background). |

## Subscribe and send the token to the server

The app asks for the permission through the plugin `local-notifications`, and then subscribes:

```lua
local async = require('async')
local localNotifications = require('local-notifications')
local pushNotifications = require('push-notifications')

pushNotifications.on('subscribed', function(subscription)
    print('Send this to the server of the app: ' .. subscription.service .. ' ' .. subscription.token)
end)

async.spawn(function()
    if localNotifications.requestPermissionAsync():await() ~= 'granted' then
        return
    end
    local subscription, message, failure = pushNotifications.subscribeAsync({timeout = 30}):await()
    if not subscription then
        print(failure.code .. ': ' .. message)
    end
end)
```

A subscription is a table with these fields:

| Field | Services | Meaning |
| --- | --- | --- |
| `service` | All | The push service that the server speaks to: `'apns'`, `'fcm'`, `'webPush'` or `'wns'`. |
| `token` | All | What the server addresses the device by, as text: the device token of APNs in hexadecimal, the Firebase installation ID of FCM, the endpoint of Web Push or the channel URI of WNS. |
| `environment` | `apns` | `'development'` or `'production'`, which picks the host that the server sends to. |
| `topic` | `apns` | The bundle identifier of the app, which the server names in `apns-topic`. |
| `keys` | `webPush` | The table `{p256dh, auth}` that the server encrypts each message with. |
| `expiresAt` | `wns`, and `webPush` where the browser gives one | The Unix time in seconds when the token ends. |

**Store the token, not the event.** The event `subscribed` comes after each `subscribeAsync`, at every start of the app while the device is subscribed, and when the service changes the token. So most of the times it carries a token that the server knows already. The server keeps one row for each `token` and writes it again when it comes, and it never counts the events. It deletes the row once the service says that the token ended, such as with the status `410` of APNs, Web Push and WNS.

**The token of Android is the Firebase installation ID.** Google [deprecates the registration tokens](https://firebase.google.com/docs/cloud-messaging/migrate/tokens-to-fids) of FCM on every platform, and a server addresses the installation ID in the field `fid` of a message. So the plugin gives the installation ID and never a registration token.

## Messages

Each message reaches the app as a table:

| Field | Type | Meaning |
| --- | --- | --- |
| `title`, `body` | string | The texts of the notification. A silent message has none, and neither has the tap on a notification that FCM showed while the app was in the background, so put what the app needs into `data`. |
| `data` | table | The data of the server: every key besides `aps` on Apple platforms, the `data` of FCM, whose values are all text, and the `data` of the message on the web and Windows. |
| `silent` | boolean | Whether the message shows nothing. |

| Platform | What the event `received` tells | What the event `opened` tells |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, visionOS, macOS | Notifications while the app is in front, and silent messages. | Every tap. |
| tvOS | Silent messages. | Nothing, since Apple TV shows a notification only as the number on the icon of the app. |
| Android | Notifications while the app is in front, and messages with `data` alone, which are silent. | Every tap. |
| Web | Messages while a page of the app is in front. | Every tap, also the one that opens the page. |
| Windows | Notifications while the app is in front, and raw notifications while it runs, which are silent. | The taps on notifications whose `launch` holds a [link of the plugin](#windows). |

### Silent messages in the background

A silent message wakes the app in the background on Apple platforms and Android. The app hears it through the event `received` once it runs again, since the system halts it right after. With `backgroundTask` set to `true`, the plugin starts the background task `push-notifications.received` as well, which runs the app for up to 25 seconds on Apple platforms and 20 seconds on Android, until the app finishes it. An app that no window shows runs `source/background.lua` for it, as the [lifecycle guide](https://github.com/haylen-org/haylen/blob/main/docs/core/lifecycle.md#background-tasks) describes:

```lua
-- source/background.lua
local events = require('haylen.events')
local haylen = require('haylen')
local pushNotifications = require('push-notifications')

pushNotifications.on('received', function(message)
    print('The server sent ' .. tostring(message.data.kind) .. '.')
end)

events.on('backgroundTaskStarted', function(event)
    if event.name == 'push-notifications.received' then
        haylen.finishBackgroundTask(event.task, {succeeded = true})
    end
end)
```

Every app that sets `backgroundTask` finishes the task, or the system counts the wake-up as failed and sends fewer of them.

## Setup

### Apple platforms

1. Turn on the capability Push Notifications for the identifier of the app in the Apple Developer portal, and sign with a provisioning profile that has it.
2. Create a key for APNs in the portal, under Keys, and give it to your server. The app never holds it.
3. Set `apsEnvironment` to `production` for the builds of the App Store and TestFlight.
4. On the Mac, set `macApsEnvironment` once the app signs with a provisioning profile that grants the entitlement. A Mac refuses to start an app that carries the entitlement without one, so the plugin leaves it out until then, and `subscribeAsync` fails with the code `unsupported` and the entitlement in `data.missing`.

The plugin adds the background mode `remote-notification` on every Apple platform but the Mac. It hears the notification center through the plugin `local-notifications` and answers only for the notifications of the server.

Apple TV shows no banners, lists or sounds, only a badge on the icon of the app. A message whose `aps` holds a `badge` changes that number once the person allowed it with `localNotifications.requestPermissionAsync()`, and the app itself hears the silent messages alone.

### Android

1. Add the Android app to a Firebase project and download its `google-services.json`, which `servicesJson` names. The app needs no other Firebase plugin.
2. Devices and emulators need the services of Google Play. On a device without them `subscribeAsync` fails with the code `unavailable`.

FCM registers no device before the app subscribes. The notifications use the bell of `res/drawable/push_notifications_icon.xml`, and an app shows its own icon with a drawable of the same name in its Android project.

### Web

1. Make a VAPID key pair on your server, for example with the library `web-push` of Node.js, and give its public key to `vapidKey`. The private key stays on the server.
2. Serve the site over HTTPS, or from `localhost`.

A subscription of the web needs the permission, so `subscribeAsync` fails with the code `denied` until the person allows notifications. The browser requires that every message shows something to the person, so the web has no silent messages. With `showInForeground` set to `false`, a message that a page in front takes shows no notification. Some browsers, such as Safari, end the subscription of a site that does so repeatedly, so leave it at `true` for them. Safari on iPhones and iPads offers push only to a site that the person added to the home screen, and `subscribeAsync` fails with the code `unsupported` elsewhere there.

### Windows

1. Windows gives a push channel only to an app with a package identity, so package it with `haylen app package <app> --target windows --format msix`. Any other build fails `subscribeAsync` with the code `unsupported` and the package in `data.missing`.
2. Register the app in the Partner Center of Microsoft, give the package the identity of the store in its `AppxManifest.xml`, and give your server the Package SID and the secret of the app, as the [overview of WNS](https://learn.microsoft.com/en-us/windows/apps/develop/notifications/push-notifications/wns-overview) describes. Without that identity WNS gives no channel, and `subscribeAsync` fails with the code `unavailable`.
3. Set `windowsScheme` to a scheme of the app. The server writes a link of that scheme into the `launch` of each toast, `<scheme>:push-notification?<message>`, where the message is the JSON object `{"title", "body", "data"}` in percent encoding. The tap opens the app with the link, and the plugin turns it into the event `opened`. The app also hears the link as `linkOpened`, as every link of its schemes, so its routes ignore the path `push-notification`.

A tap on a toast without such a link only opens the app. Raw notifications reach the app only while it runs. A channel ends after 30 days, and every start of the app asks for a new one while it is subscribed.

## Send from a server

These commands show the request of each service. Replace each `<...>` with a value of your own, and keep every key and secret on the server.

APNs takes a token of the key of step 2 as [Apple describes](https://developer.apple.com/documentation/usernotifications/establishing-a-token-based-connection-to-apns). The host is `api.sandbox.push.apple.com` for the environment `development` and `api.push.apple.com` for `production`:

```sh
curl --http2 "https://api.sandbox.push.apple.com/3/device/<token>" \
  --header "authorization: bearer <provider token>" \
  --header "apns-topic: <topic>" \
  --header "apns-push-type: alert" \
  --data '{"aps": {"alert": {"title": "New level", "body": "The reef is open."}, "sound": "default"}, "screen": "reef"}'
```

A silent message has the header `apns-push-type: background`, the header `apns-priority: 5` and the payload `{"aps": {"content-available": 1}, "kind": "refresh"}`.

FCM takes an access token of a service account of the Firebase project, as [Google describes](https://firebase.google.com/docs/cloud-messaging/send/v1-api):

```sh
curl "https://fcm.googleapis.com/v1/projects/<project id>/messages:send" \
  --header "Authorization: Bearer <access token>" \
  --header "Content-Type: application/json" \
  --data '{"message": {"fid": "<token>", "notification": {"title": "New level", "body": "The reef is open."}, "data": {"screen": "reef"}}}'
```

A silent message leaves `notification` out, and `"android": {"priority": "high"}` wakes a device that sleeps.

Web Push encrypts each message with the `keys` of the subscription, so a server uses a library, such as `web-push` of Node.js:

```js
import webPush from "web-push";

webPush.setVapidDetails("mailto:<address>", process.env.VAPID_PUBLIC_KEY, process.env.VAPID_PRIVATE_KEY);
const message = { title: "New level", body: "The reef is open.", icon: "/icon.png", data: { screen: "reef" } };
await webPush.sendNotification({ endpoint: subscription.token, keys: subscription.keys }, JSON.stringify(message));
```

WNS takes an access token for the Package SID and the secret, and the toast as XML. The server sends only to addresses of the domain `notify.windows.com`:

```sh
curl "https://login.live.com/accesstoken.srf" \
  --data-urlencode "grant_type=client_credentials" \
  --data-urlencode "client_id=<Package SID>" \
  --data-urlencode "client_secret=<secret>" \
  --data-urlencode "scope=notify.windows.com"

curl "<token>" \
  --header "Authorization: Bearer <access token>" \
  --header "Content-Type: text/xml" \
  --header "X-WNS-Type: wns/toast" \
  --data '<toast activationType="protocol" launch="my-app:push-notification?%7B%22data%22%3A%7B%22screen%22%3A%22reef%22%7D%7D"><visual><binding template="ToastGeneric"><text>New level</text><text>The reef is open.</text></binding></visual></toast>'
```

A silent message has the header `X-WNS-Type: wns/raw`, the header `Content-Type: application/octet-stream` and the data of the app as JSON, such as `{"kind": "refresh"}`.

## Platforms without the plugin

| Platform | Reason |
| --- | --- |
| Linux | The system has no push service. An app receives messages only over a connection of its own while it runs, such as a WebSocket of `haylen.net`. |
| macOS in the desktop player | The player has no app bundle, and APNs serves only an app with one. The macOS app, `haylen app run --target macos`, runs the Apple part. |

On these platforms `pushNotifications.supported()` is `false`, and `subscribeAsync` and `unsubscribeAsync` fail with the code `unsupported` and the reason. The desktop player of Windows runs the engine part, which answers `unsupported` too, since the player has no package identity.

## Lua API

```lua
local pushNotifications = require('push-notifications')
```

The events of the plugin reach `pushNotifications.on(event, listener, options)`, which raises `The plugin "push-notifications" has no event "<event>". Its events are "opened", "received" and "subscribed".` for any other name.

### pushNotifications.supported()

Whether the native part of the plugin runs on this platform.

### pushNotifications.subscribeAsync(options)

Subscribes the device to the push service of its system and returns a promise whose `await` gives the [subscription](#subscribe-and-send-the-token-to-the-server). The device stays subscribed until `unsubscribeAsync`, also over the next starts of the app. The table `options` takes the `owner`, the `cancel` and the `timeout` of a call of `haylen.bridge`. APNs answers a device without a connection only once it has one, so give a `timeout`.

The subscription itself needs no permission on Apple platforms, Android and Windows, but the notifications show only once the person allowed them. The call fails with these codes:

| Code | When |
| --- | --- |
| `denied` | The person has not allowed notifications, which the web needs before it subscribes. |
| `notConfigured` | The `google-services.json` of Android names no valid Firebase project. |
| `unavailable` | The push service gave no token, with its reason in the message. |
| `unsupported` | The platform or this build has no push service, with what is missing in `data.missing` where the app can add it. |

### pushNotifications.unsubscribeAsync(options)

Ends the subscription, so messages to its token no longer arrive. Returns a promise whose `await` gives `{}`. Tell the server to forget the token as well.

```lua
require('push-notifications').unsubscribeAsync()
```

### pushNotifications.on('subscribed', listener, options)

Calls `listener(subscription)` after each `subscribeAsync`, at every start of the app while the device is subscribed, and when the service changes the token. The event is retained, so the subscription that came before the app listened reaches the first listener. Returns the connection of the listener, whose `disconnect()` stops it. The table `options` takes the `owner` of the listener.

### pushNotifications.on('received', listener, options)

Calls `listener({title, body, data, silent})` for a message that arrives while the app is in front and for a silent message, as [Messages](#messages) lists. The event is retained. Returns the connection of the listener.

```lua
require('push-notifications').on('received', function(message)
    if message.silent then
        print('Load the news again.')
    else
        print(message.title .. ': ' .. message.body)
    end
end)
```

### pushNotifications.on('opened', listener, options)

Calls `listener({title, body, data, silent})` when the person taps the notification of a message. The event is retained, so the tap that launched the app reaches the first listener, such as one that `source/main.lua` adds. Returns the connection of the listener.

```lua
require('push-notifications').on('opened', function(message)
    if message.data.screen == 'reef' then
        print('Show the reef.')
    end
end)
```

## Native API

| Method or event | Params or payload | Answer |
| --- | --- | --- |
| `push-notifications.subscribe` | `{}` | The subscription |
| `push-notifications.unsubscribe` | `{}` | `{}` |
| `push-notifications.subscribed` (retained event) | The subscription | |
| `push-notifications.received` (retained event) | `{title, body, data, silent}` | |
| `push-notifications.opened` (retained event) | `{title, body, data, silent}` | |
| `push-notifications.configure` (Windows) | `{showInForeground}` | `{}` |
| `push-notifications.open` (Windows) | `{url}` | `{}` |

On Windows the Lua module sends `push-notifications.configure` as it loads, and hands every link that opened the app to `push-notifications.open`, which sends `opened` for a link of the plugin and ignores any other.

## Sample

The app in `sample/` references the plugin with `"path": ".."`, has a button for every call and writes every answer, message and tap on screen. Its configuration files hold placeholders that name no real project, so on Android `subscribeAsync` answers `unavailable` until you put a file of your own in their place:

```sh
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
```

A simulator shows the messages that the command `xcrun simctl push booted com.haylen.app.pushnotifications message.json` hands it, where `message.json` holds the payload of APNs.

The UI tests of the web let the browser deliver a message to the service worker of the site and check that the app hears it, and that a subscription without the permission fails with `denied`:

```sh
haylen app test sample --target web
```

## License

MIT, like Haylen.
