# 🔔 Local Notifications

The Local Notifications plugin gives [Haylen](https://github.com/haylen-org/haylen) apps local notifications: the app schedules a notification for a number of seconds from now or for a date, cancels it, lists the notifications that wait and the ones that show, and hears the tap of the person on one of them, also the tap that launched the app. It owns the permission `notifications`, which the app checks and asks for with `localNotifications.permissionAsync()` and `localNotifications.requestPermissionAsync()` of the plugin, which the [System Permissions](../system-permissions) plugin answers. It uses the APIs of each platform alone.

| Platform | Native part | What it uses |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS and the macOS app | `apple/LocalNotificationsPlugin.swift` | UserNotifications, with the delegate of the notification center in `apple/Notifications.swift`, which the plugin owns and shares with the plugins that depend on it. |
| Android | The library module in `android/` | `AlarmManager` for the notifications that wait, `NotificationManager` with two channels, and `HaylenLinkActivity` of the `haylen-links` library for the taps. |
| Web | `web/local-notifications.js` | The Notification API. |
| Windows | The engine part of `engine/`, C++ | The toasts of `Windows.UI.Notifications` under the AppUserModelID of the Start menu shortcut of the app, with a toast activator of COM for the taps, through C++/WinRT. |
| Linux | The engine part of `engine/`, C++, and `source/linux.lua` | The notification server of the desktop, `org.freedesktop.Notifications` on the session bus, through libdbus. |

The engine part of `engine/` is a plugin of the plugin contract of the engine, which `parts.engine` of `plugin.json` names for Windows and Linux. The tooling builds it with CMake against the desktop SDK of the engine, every app of the plugin on Windows and Linux links it in, and the desktop player loads it as a library. It joins every engine of the app and answers the methods of the plugin. Its process part, which starts before the first app, takes the taps on the toasts of Windows, so a tap that comes while the app restarts reaches the next one.

## Installation

The plugin depends on the [System Permissions](../system-permissions) plugin, which owns the contract of permissions, so the app lists both:

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path system-permissions --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path local-notifications --reference --app my-app
```

The commands list the plugins in the `plugins` section of the `haylen.json` of the app as references to their folders in the repository of the Haylen plugins:

```json
{
    "plugins": {
        "system-permissions": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "system-permissions"
        },
        "local-notifications": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "local-notifications"
        }
    }
}
```

Without `--reference`, each command copies its plugin into `plugins/<id>/` of the app instead. A parameter that the entry leaves out takes its default from `plugin.json`, so the app follows the defaults of newer versions of the plugin. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

| Parameter | Platforms | Type | Default | Meaning |
| --- | --- | --- | --- | --- |
| `channelName` | Android | string | `Notifications` | The name of the notification channel with sound, which the person sees in the settings of the app. |
| `silentChannelName` | Android | string | `Silent notifications` | The name of the notification channel without sound, which the notifications with `sound = false` use. |

## Setup

### Apple platforms

The plugin declares `UserNotifications.framework`, which the app then links. As its plugin class loads, while the app launches and before launching ends, the plugin makes its object `Notifications` the delegate of the notification center, so the system hands it the tap that launched the app. Nothing else is needed. The notifications of the plugin show while the app is in front too. Another plugin that posts or receives notifications, such as `firebase-messaging`, never replaces that delegate: it depends on this plugin and receives the events of the center through the [delegate of the notification center](#the-delegate-of-the-notification-center).

### Apple TV

Apple TV shows no banners, lists or sounds of notifications, only a number on the icon of the app. So the plugin asks the person there for the permission of that number alone, and a notification is its `badge`: `scheduleAsync` sets the number at the moment that it names, and fails with the code `unsupported` for a notification without a `badge`. The system gives the texts and the data of a notification back to no app there, so `pendingAsync` lists each one as `{id, date}`, `deliveredAsync` fails with `unsupported` and the event `opened` hears nothing.

```lua
local async = require('async')
local localNotifications = require('local-notifications')

async.spawn(function()
    local scheduled, message = localNotifications.scheduleAsync({id = 'episode', title = 'A new episode', seconds = 3600, badge = 1}):await()
    print(scheduled and 'The icon shows a 1 in an hour.' or message)
end)
```

### Android

The plugin declares the permission `POST_NOTIFICATIONS`, which Android 13 and later ask the person for, and `RECEIVE_BOOT_COMPLETED`, after which it sets the alarms of the notifications that wait again, since a restart of the device drops every alarm. Each notification waits for an alarm that goes off while the device idles too, at about its time: Android may move it by some minutes while the device sleeps, since the plugin uses no exact alarms, which Android keeps for alarm clocks and calendars. A force stop of the app drops its alarms until the app starts again, and every start of the app sets them again.

The small icon of the notifications is the bell of `res/drawable/notifications_icon.xml`. An app shows its own icon with a drawable of the same name in `app/src/main/res/drawable/` of its Android project, which wins over the one of the plugin. The status bar tints the icon, so it is white with transparency.

### Web

The page must be a secure context, served over HTTPS or from `localhost`. The page of a Haylen app has no service worker, so:

- a notification waits in a timer of the page and shows only while the page stays open, and a hidden tab may show it late, since browsers slow down the timers of hidden pages;
- `deliveredAsync` fails with the code `unsupported`, since only a service worker lists the notifications that the browser shows;
- browsers on phones, such as Chrome on Android, show notifications only through a service worker, so there a notification does not show and the console says why.

### Windows

The engine part calls the Windows Runtime through C++/WinRT, whose headers come with the Windows SDK. Windows keeps the toasts that wait while the app is closed, as Apple platforms and Android do. Windows shows the toasts of a desktop app only under the AppUserModelID of a shortcut of the Start menu, and it hands the tap on a toast to the COM class that the shortcut names as its toast activator, which it starts the app for when the app is closed. So the installer of the app creates that shortcut, with the identifier of `haylen.json` as its AppUserModelID, and registers the class as a local server of the executable. The plugin looks for both as the app starts, so an app that the tap on a toast started hears the tap in the event `opened` without any other call. Work that the app asked for right before it ended, such as a schedule or a cancel, still reaches Windows. An app that another app embeds takes no taps, since a tap on its toasts starts the app that its installer put on the computer. Without them every call fails with the code `unsupported` and the sentence that names the shortcut, `localNotifications.permissionAsync()` among them, whose `data.missing` names it, and the log says once what is missing. An app that `haylen app run --target windows` starts has no such shortcut until its installer ran on the computer.

The installer that `haylen app package --target windows --format installer` makes with Inno Setup through CPack gives its shortcuts no AppUserModelID and registers no toast activator, and neither `haylen.json` nor `plugin.json` has a key that adds them. So an app that this installer puts on the computer shows no toasts of the plugin, and the plugin answers `unsupported` with `data.missing` as above. This is a gap of the Windows project that the tooling generates. An installer that shows the toasts holds the shortcuts, the class and the run at the end of the setup, with the name, the executable and the identifier of the app and a class id of its own that never changes, such as one that the command `uuidgen` makes, as in this Inno Setup script:

```ini
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Icons]
Name: "{autoprograms}\My App"; Filename: "{app}\my-app.exe"; AppUserModelID: "com.example.myapp"; AppUserModelToastActivatorCLSID: "8A3B1C2D-4E5F-4A6B-9C7D-0E1F2A3B4C5D"
Name: "{autodesktop}\My App"; Filename: "{app}\my-app.exe"; AppUserModelID: "com.example.myapp"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\CLSID\{{8A3B1C2D-4E5F-4A6B-9C7D-0E1F2A3B4C5D}\LocalServer32"; ValueType: string; ValueData: """{app}\my-app.exe"""; Flags: uninsdeletekey

[Run]
Filename: "{app}\my-app.exe"; Description: "{cm:LaunchProgram,My App}"; Flags: nowait postinstall skipifsilent
```

Windows keeps no setting of the notifications of an app until the app showed its first toast, so until then `localNotifications.permissionAsync()` answers `unknown`, and a schedule goes on. The person turns the notifications of the app off in the settings of Windows, and then the permission answers `denied`. Windows takes ids of at most 64 characters, and it has no badge on the icon of a desktop app, so `badge` changes nothing there.

### Linux

The engine part links libdbus, whose headers come with the package `libdbus-1-dev` of Debian and Ubuntu, or `dbus-devel` of Fedora, which the machine that builds the app needs. The notification server of the desktop shows each notification at once and keeps none that waits, so the Lua module waits for each notification with the event loop of the app, while the app runs. A notification whose time comes while the app is closed does not show. A notification that the app shows or closes right before it ends still reaches the server. The end of an app takes about a tenth of a second at most, and only a daemon of the session bus that hangs while the plugin connects to it can hold the end for longer, up to the 25 seconds that libdbus waits for it. The server names the app after the desktop entry that the Linux project of Haylen installs under the identifier of the app.

## What each platform answers

| Platform | `localNotifications.permissionAsync()` | `deliveredAsync` | The tap that launched the app |
| --- | --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, visionOS, macOS | `prompt` until the person answers, then `granted` or `denied`. A provisional or an ephemeral authorization counts as `granted`. | The notifications in the Notification Center. | Reaches the event `opened`. |
| tvOS | `prompt` until the person answers, then `granted` or `denied`, for the number on the icon alone. | Fails with `unsupported`. | Apple TV has no notification to tap. |
| Android 13 and later | `prompt` until the person answers, then `granted` or `denied`, and `denied` once Android no longer asks. | The notifications that the notification shade shows. | Reaches the event `opened`. |
| Android 12 and earlier | `granted`, or `denied` when the person turned the notifications of the app off in the settings, which no prompt turns on again. | The notifications that the notification shade shows. | Reaches the event `opened`. |
| Web | `prompt` until the person answers, then `granted` or `denied`. | Fails with `unsupported`. | The page shows notifications only while it is open, so a tap reaches the page that runs. |
| Windows | A failure with the code `unsupported`, the sentence that names the shortcut of the installer and `data.missing` without it, `unknown` until the app showed its first toast, then `granted`, or `denied` once the person turned the notifications of the app off. | The toasts of the plugin in the notification center of Windows. | Windows starts the app through its toast activator, and the tap reaches the listeners of the event `opened`. |
| Linux | `granted` while a notification server runs on the session bus, and a failure with the code `unsupported` and the reason otherwise. | The notifications that the server shows, until the person closes them. | The server reports taps only to the app that runs. |

## Platforms without the plugin

| Platform | Reason |
| --- | --- |
| macOS in the desktop player | The player of `haylen app run` runs without an app bundle, and the system keeps notifications only for an app with one. The macOS app, `haylen app run --target macos`, runs the Apple part. |

There the plugin has no native part, so `localNotifications.supported()` is `false` and every call fails with the code `noHandler`, `localNotifications.permissionAsync()` and `localNotifications.requestPermissionAsync()` among them.

## Lua API

```lua
local localNotifications = require('local-notifications')
```

The events of the plugin reach `localNotifications.on(event, listener, options)`, which raises `The plugin "local-notifications" has no event "<event>". Its only event is "opened".` for any other name.

### localNotifications.supported()

Whether the native part of the plugin runs on this platform. Without it every call fails with the code `noHandler`.

### localNotifications.permissionAsync()

Reads the state of the permission `notifications`, which the plugin owns, without asking the person. It returns a promise of a call of `haylen.bridge` whose `await` gives `'granted'`, `'prompt'`, `'denied'` or `'unknown'`, as [what each platform answers](#what-each-platform-answers) lists. A platform without the capability fails the call with the code `unsupported` and the reason, with `data.missing` for a requirement that the project lacks, and a platform without the native part fails it with `noHandler`, as every call of the plugin. Like every bridge call, a failure that nothing awaits stops the app.

```lua
local async = require('async')
local localNotifications = require('local-notifications')

async.spawn(function()
    local state, _, failure = localNotifications.permissionAsync():await()
    print(state and 'The notifications are ' .. state .. '.' or failure.code .. ': ' .. failure.message)
end)
```

### localNotifications.requestPermissionAsync()

Asks the person for the permission `notifications` with the prompt of the system, only while the state is `'prompt'`, and returns a promise of a call of `haylen.bridge` whose `await` gives the state that the person left. Any other state answers at once, without a prompt. A platform without the capability fails the call with the code `unsupported` and the reason, with `data.missing` for a requirement that the project lacks, and a platform without the native part fails it with `noHandler`. Like every bridge call, a failure that nothing awaits stops the app.

Every call that posts a notification asks for the permission first where the app does not hold it yet, so an app may ask at a moment that it picks instead. A call that the person refused fails with the code `denied` and the sentence `The person has not allowed notifications. Ask for it with "localNotifications.requestPermissionAsync('notifications')", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.`.

```lua
local async = require('async')
local localNotifications = require('local-notifications')

async.spawn(function()
    local state, _, failure = localNotifications.requestPermissionAsync():await()
    if failure and failure.code == 'unsupported' then
        print('This device shows no notifications: ' .. failure.message)
    else
        print(state and 'The notifications are ' .. state .. '.' or failure.message)
    end
end)
```

### localNotifications.scheduleAsync(options)

Schedules a notification and returns a promise whose `await` gives `{id, date}`, with the Unix time in seconds when the notification shows. A notification with the id of another notification of the app replaces it. The table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | string | Required | The id of the notification, which `cancelAsync`, the lists and the event `opened` give back. |
| `title` | string | Required | The title of the notification. |
| `body` | string | `''` | The text under the title. |
| `seconds` | number | | The seconds from now after which the notification shows, above `0`. Apple platforms wait at least one second. |
| `date` | number | | The Unix time in seconds when the notification shows, such as `os.time() + 3600`, which must not have passed. A notification takes either `seconds` or `date`. On Apple platforms a date follows a change of the clock or of the time zone. |
| `sound` | boolean | `true` | Whether the notification plays the sound of the system. |
| `badge` | integer | | The number on the icon of the app, `0` to clear it, on Apple platforms and on the launchers of Android that show numbers. |
| `data` | any JSON value | | Data of the app that the event `opened` and the lists give back. |

The call fails with the code `denied` when the person refused the permission, and with `unsupported` where the platform cannot show notifications. Options that are not valid raise an error at once: `The function "localNotifications.scheduleAsync" takes a table of options.`, `Unknown option "<key>".`, `A notification needs an "id" that is a string with at least one character.`, `The notification "<id>" needs a "title" that is a string.`, `The "body" of the notification "<id>" is a string.`, `The "sound" of the notification "<id>" is a boolean.`, `The "badge" of the notification "<id>" is an integer of 0 or more.`, `The notification "<id>" needs either "seconds" or "date".`, `The "seconds" of the notification "<id>" are a number above 0.` and `The "date" of the notification "<id>" is a Unix time in seconds that has not passed yet.`.

```lua
local async = require('async')
local localNotifications = require('local-notifications')

async.spawn(function()
    local scheduled, message = localNotifications.scheduleAsync({id = 'energy', title = 'Energy is full', body = 'Come back and play.', seconds = 3600, data = {screen = 'map'}}):await()
    print(scheduled and ('It shows at ' .. os.date('%H:%M', math.floor(scheduled.date)) .. '.') or message)
end)
```

### localNotifications.cancelAsync(id)

Cancels the notification `id`, whether it still waits or already shows. Returns a promise whose `await` gives `{}`. An id that names no notification changes nothing. An id that is not a string raises `The function "localNotifications.cancelAsync" takes the id of a notification, a string with at least one character.`.

```lua
require('local-notifications').cancelAsync('energy')
```

### localNotifications.cancelAllAsync()

Cancels every notification of the plugin, those that wait and those that show. Notifications that other plugins post stay. Returns a promise whose `await` gives `{}`.

### localNotifications.pendingAsync()

Returns a promise whose `await` gives the list of the notifications that wait, in the order of their dates, each `{id, title, body, date, data}` with the Unix time in seconds when it shows.

```lua
local async = require('async')
local localNotifications = require('local-notifications')

async.spawn(function()
    for _, notification in ipairs(localNotifications.pendingAsync():await()) do
        print(notification.id .. ' shows at ' .. os.date('%c', math.floor(notification.date)) .. '.')
    end
end)
```

### localNotifications.deliveredAsync()

Returns a promise whose `await` gives the list of the notifications of the plugin that the system shows, in the order they showed, each `{id, title, body, date, data}` with the Unix time in seconds when it showed. It fails with the code `unsupported` on the web and on Apple TV.

### localNotifications.on('opened', listener, options)

Calls `listener({id, data})` when the person taps a notification of the plugin, and returns the connection of the listener, whose `disconnect()` stops it. The event is retained, so the tap that launched the app reaches the first listener, such as one that `source/main.lua` adds. The table `options` takes the `owner` of the listener, which ends it with its owner.

```lua
local localNotifications = require('local-notifications')

localNotifications.on('opened', function(event)
    print('The person opened ' .. event.id .. '.')
    if event.data and event.data.screen == 'map' then
        print('Show the map.')
    end
end)
```

## Native API

| Method or event | Params or payload | Answer |
| --- | --- | --- |
| `local-notifications.schedule` | `{id, title, body, seconds or date, sound, badge, data}` | `{id, date}` |
| `local-notifications.cancel` | `{id}` | `{}` |
| `local-notifications.cancelAll` | `{}` | `{}` |
| `local-notifications.pending` | `{}` | `[{id, title, body, date, data}]` |
| `local-notifications.delivered` | `{}` | `[{id, title, body, date, data}]` |
| `local-notifications.permission`, `local-notifications.requestPermission` | `{name}` | The name of the state, or a failure with the code `unsupported`, the reason and `data.missing`, which the System Permissions plugin answers on Apple platforms, Android and the web, and the engine part answers on Windows and Linux |
| `local-notifications.opened` (retained event) | `{id, data}` | |
| `local-notifications.configure` (Windows) | `{identifier}` | `{}` |
| `local-notifications.show`, `local-notifications.showSilent` (Linux) | The title, the body, the name of the app and its identifier as four byte buffers | `{serverId}` |
| `local-notifications.close` (Linux) | `[serverId]` | `{}` |
| `local-notifications.activated` (Linux event) | `{serverId}` | |
| `local-notifications.closed` (Linux event) | `{serverId}` | |

On Windows the engine part answers the methods of the plugin, once the Lua module sent it `local-notifications.configure` with the identifier of the app as it loads, and its process part sends the tap as `local-notifications.opened`.

On Linux the Lua module serves `schedule`, `cancel`, `cancelAll`, `pending`, `delivered` and `onOpened` itself, with no bridge call, and the engine part answers `local-notifications.show`, `local-notifications.showSilent`, `local-notifications.close` and the permission. The engine part sends `local-notifications.activated` when the person clicks a notification, which the Lua module hands to the listeners of `onOpened`, keeping the taps that come before the first listener as the retained event `local-notifications.opened` does on the other platforms, and `local-notifications.closed` when the notification goes away.

### The delegate of the notification center

On Apple platforms the plugin owns the delegate of `UNUserNotificationCenter`, and a plugin that depends on it receives the notifications and the responses of the center through the Swift protocol `NotificationsDelegate` of `apple/NotificationsDelegate.swift`. Both methods are optional, and the delegates hear them on the main thread:

| Method | What the delegate does |
| --- | --- |
| `userNotificationCenter(_:willPresent:withCompletionHandler:)` | Answers once with the presentation options of a notification that arrives while the app is in front. The notification shows with the union of the options of every delegate, so a delegate answers `[]` for a notification that is not its own. |
| `userNotificationCenter(_:didReceive:withCompletionHandler:)` | Handles the response to a notification, such as a tap, and calls the completion handler once. The center hears that the response was handled once every delegate called it. |

The plugin class of the dependent plugin adopts the protocol and registers itself with `Notifications.addDelegate(_:)` in its `start(with:)`, which runs while the app launches, after the plugin `local-notifications` loaded, so it also receives the response to a notification that launched the app. The delegates hear each event in the order they registered, this plugin first. The plugin lists `notifications` in the `dependencies` of its `plugin.json`, so the app takes both, and its Swift reaches the protocol in the same app target:

```swift
@objc(MessagesPlugin)
final class MessagesPlugin: NSObject, HaylenPlugin, NotificationsDelegate {
    func start(with context: HaylenPluginContext) {
        Notifications.addDelegate(self)
    }

    func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        completionHandler(notification.request.identifier.hasPrefix("messages.") ? [.banner, .sound] : [])
    }
}
```

## Sample

The app in `sample/` references the plugin with `"path": ".."` and has a button for every call, with the answers on screen:

```sh
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
haylen app run sample --target windows
```

The UI tests in `sample/ui-tests` allow the notifications in the prompt or the dialog of the system, schedule one, and tap it while the sample shows, from the home screen and after the sample ended or left the recent apps, so the tap reaches the listeners of the event `opened` each time, and they check the lists of what waits and what showed. They run on the iOS simulator and the Android emulator, and on devices:

```sh
haylen app test sample --target ios-simulator
haylen app test sample --target android
```

## License

MIT, like Haylen.
