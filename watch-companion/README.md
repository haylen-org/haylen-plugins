# ⌚ Watch Companion

The Watch Companion plugin for [Haylen](https://github.com/haylen-org/haylen) apps brings a watch app with the app of the phone: a SwiftUI app on the Apple Watch and a Compose app on Wear OS, which run on the watch without the engine. The app of the phone describes the screens of the watch as Lua tables, lists of texts, buttons, toggles, gauges, images and links to other screens, which the watch keeps for when the phone is away, and a summary that the complications of the watch face and the tile of Wear OS show. The buttons and toggles that the person uses on the watch reach the app as the event `action`, which wakes the app of the phone without a window when it does not run, and the text that the app answers shows on the watch. Its Lua API is the same on every platform.

| Platform | Native part | Watch |
| --- | --- | --- |
| iOS and iPadOS | `apple/`, with the watch app in `watch/` | The Apple Watch that pairs with the iPhone, through WatchConnectivity, with the complications of WidgetKit. An iPad pairs with no watch, so its calls answer `unsupported`. |
| Android | The library module in `android/`, with the watch app in `wear/` | The Wear OS watches that pair with the phone, through the Data Layer of Google Play services, with a tile and complications. |
| Mac Catalyst, tvOS, visionOS, macOS, Web, Windows, Linux | None | None. The module loads, `watch.supported()` is `false`, `watch.stateAsync` resolves with every field `false` and the other calls reject with the code `unsupported`, so one app runs everywhere. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path watch-companion --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins. Without `--reference`, the command copies the plugin into `plugins/watch-companion/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

| Parameter | Platforms | Default | Meaning |
| --- | --- | --- | --- |
| `appGroup` | iOS | None | The app group that the watch app and its complications share, such as `group.com.example.app`, which keeps the summary that the complications show. |

```json
{
    "plugins": {
        "watch-companion": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "watch-companion",
            "parameters": {
                "appGroup": "group.com.example.app"
            }
        }
    }
}
```

## Setup

- **Apple Watch.** The plugin links `WatchConnectivity.framework` into the app of the iPhone and adds the watch app `Watch`, the target `<identifier>.watchkitapp`, with the extension of its complications, `<identifier>.watchkitapp.widgets`, for watchOS 10 and later. The watch app installs with the app of the iPhone, unless the person turned off the automatic installs of the Watch app. The app group of `appGroup` joins the entitlements of the watch app, so the signing profiles of the team list it, as Apple requires of every app group. The simulators show the watch app on a watch simulator that pairs with an iPhone simulator.
- **Wear OS.** The plugin adds the watch app `Watch`, the module `companions/watch/` of the generated project with the identifier, the version and the signing of the app, for Wear OS 3 and later. Google Play delivers it to the watches of the phone as the Wear OS form factor of the same app, which the release of the app declares. The phone and the watch find each other through the capabilities `watch_companion_phone` and `watch_companion_watch` of the Data Layer, and the Data Layer joins only apps with the same identifier and the same signing key. The emulator shows the watch app on a Wear OS emulator that pairs with a phone emulator through the Wear OS app.
- **Waking the app.** On iOS an action wakes the app of the iPhone in the background when the watch reaches the phone, and an action that the watch sends while the phone is away waits in the queue of WatchConnectivity and arrives with the flag `queued`. On Android an action reaches the service `WatchCompanionService` of the plugin, which starts the app of the phone without a window, and an action of a watch that does not reach the phone waits as a data item until it does. Both hold the engine while the app answers, so the app answers within 20 seconds.
- **Complications.** The complications of watchOS read the summary from the app group and reload when it changes. WatchConnectivity wakes the watch app for a summary only while a complication of the app is on the active watch face and only a few times a day, which `complicationTransfers` of the state tells, and after that the summary waits until the watch app runs. The tile and the complications of Wear OS read the summary from the Data Layer whenever it changes.

## Screens

The screens are a list of tables `{id, title, items}`, and the first screen is the one the watch app opens with. Each item is a table with its `kind`, an `id` unique on its screen and the fields of its kind. The module checks every screen and every item before they reach the watch, and raises the sentence of the first mistake at the call. Images are paths of PNG files of the package, such as `watch/flag.png`, which the module reads and sends once each.

| Kind | Fields | What the watch shows |
| --- | --- | --- |
| `text` | `text`, `style` (`title`, `body` or `caption`, `body` by default) | A line of text. |
| `button` | `title`, `detail`, `image` | A button that sends the action `button`. |
| `toggle` | `title`, `on` | A switch that sends the action `toggle` with its new state. |
| `gauge` | `title`, `text`, `value`, `min` (0 by default), `max` (1 by default) | A bar filled from `min` to `max`. |
| `image` | `image`, `description` | A picture, which screen readers read by its description. |
| `link` | `title`, `detail`, `screen` | A row that opens the screen that `screen` names. |

The summary is `{title, text, value, min, max}`, where `value` from `min` to `max` fills the gauge of the complications that show one and of the tile.

| Complication or tile | watchOS | Wear OS |
| --- | --- | --- |
| A short text | `accessoryCircular`, `accessoryCorner` and `accessoryInline` | `SHORT_TEXT` |
| A long text | `accessoryRectangular` | `LONG_TEXT` |
| A gauge | `accessoryCircular` and `accessoryCorner` with a `value` | `RANGED_VALUE` |
| The tile | None | The tile `Companion` with the gauge, the title and the text. |

## Lua API

```lua
local watch = require('watch-companion')

local screens = {
    {id = 'run', title = 'Run', items = {
        {kind = 'gauge', id = 'distance', title = 'Distance', text = '3.2 km', value = 3.2, max = 5},
        {kind = 'toggle', id = 'music', title = 'Music', on = true},
        {kind = 'button', id = 'lap', title = 'Lap', image = 'watch/flag.png'},
        {kind = 'link', id = 'laps', title = 'Laps', screen = 'laps'},
    }},
    {id = 'laps', title = 'Laps', items = {
        {kind = 'text', id = 'first', text = 'Lap 1 in 5:12'},
    }},
}

watch.setScreensAsync(screens, {owner = self})
watch.setSummaryAsync({title = 'Run', text = '3.2 km', value = 3.2, max = 5}, {owner = self})

watch.onAction(function(action)
    if action.item == 'lap' then
        return 'Lap saved.'
    end
    return action.on and 'Music on.' or 'Music off.'
end, {owner = self})
```

| Function | Returns | Meaning |
| --- | --- | --- |
| `watch.supported()` | Boolean | Whether the native part of the plugin runs on this platform, which iPhones and Android phones load. |
| `watch.stateAsync(options)` | Promise of a state | The state of the watch. |
| `watch.setScreensAsync(screens, options)` | Promise of `true` | Sends the screens, which the watch keeps until the next ones. |
| `watch.setSummaryAsync(summary, options)` | Promise of `true` | Sends the summary of the complications and the tile. |
| `watch.onAction(handler, options)` | `Connection` | Calls `handler(action)` for every action of the watch, and shows the text that it returns on the watch. |
| `watch.on('stateChanged', listener, options)` | `Connection` | Calls `listener(state)` whenever the state changes. |
| `watch.on('answerFailed', listener, options)` | `Connection` | Calls `listener(failure)` when an answer did not reach the watch. |

The options of the functions that return a promise are `owner`, `cancel` and `timeout`, and the options of the functions that listen are `owner`. Any other key raises `Unknown option "<key>".`, and another event raises `The plugin "watch-companion" has no event "<event>". Its events are "answerFailed" and "stateChanged".`.

A state is `{supported, paired, installed, reachable, complicationTransfers}`: whether the phone pairs with watches at all, whether a watch pairs with it, whether the watch app is installed on it, whether the watch takes a message now and, on iOS, how many updates of the complications that wake the watch app remain today.

### Events

| Event | Payload | When |
| --- | --- | --- |
| `action` | `{id, screen, item, kind, on, queued}` | The person used a button or a toggle on the watch. The field `kind` is `button` or `toggle`, `on` is the new state of a toggle and `queued` tells whether the action waited on the watch while the phone was away. An action that woke the app waits for the first handler, and an action that no handler answers within 20 seconds shows a sentence that says so on the watch. |
| `stateChanged` | A state | A watch paired or left, the watch app installed or left, or the watch came in or out of reach. |
| `answerFailed` | `{id, message}` | On iOS, the answer to an action did not reach the watch, such as a watch that left the reach of the phone meanwhile. On Android the answer travels as the response of the request of the watch, so the watch shows the failure itself. |

## Errors

A wrong screen or summary raises a sentence at the call, such as `The link "laps" of screen "run" opens the screen "history", which the screens do not hold.`, `The field "kind" of item 2 of screen "run" is one of text, button, toggle, gauge, image and link, not slider.` or `Unknown option "<key>".`. A promise rejects with `{code, message}`:

| Code | When |
| --- | --- |
| `cancelled` | The cancellation of the call came first. |
| `unsupported` | The platform or the device pairs with no watch, such as an iPad, a desktop or an Android phone without the Wear OS app of Google. |
| `unavailable` | No watch pairs with the phone, or the watch app is not installed on it. |
| `failed` | The system refused the call, such as screens with images too large to send, with its reason. |
| `timeout` | The call took longer than its `timeout`. |

## Sample

The app in `sample/` references the plugin with `"path": ".."` as a run tracker. Its watch app shows the distance, a toggle of the music, a lap button and the list of laps, its complications and tile show the distance, and the phone logs every action of the watch and answers it. Its UI tests check the phone in `sample/ui-tests/apple/` and `sample/ui-tests/android/`, and the watch apps in `sample/ui-tests/watchos/` and `sample/ui-tests/wearos/`, where the crown scrolls the screen and the tile of Wear OS shows through the debug surface of the system.

```sh
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app test sample --target ios-simulator
haylen app test sample --target android
```

## Native API

| Method | Params | Answer |
| --- | --- | --- |
| `watch-companion.state` | `{}` | A state |
| `watch-companion.setScreens` | `{screens, images}`, with the images as byte buffers by their paths | `true` |
| `watch-companion.setSummary` | `{title, text, value, min, max}` | `true` |
| `watch-companion.reply` | `{id, text}` | `true`, or the code `expired` when the action waits for no answer |

The events of the native part are the events of the module under the prefix `watch-companion.`. The watch and the phone talk through the application context and the messages of WatchConnectivity on iOS, and on Android through the data items `/watch-companion/screens` and `/watch-companion/summary`, the request `/watch-companion/action` and the data items under `/watch-companion/actions/` of the actions that waited.

## License

MIT, like Haylen.
