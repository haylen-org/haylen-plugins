# 🎵 Audio Player

The Audio Player plugin for [Haylen](https://github.com/haylen-org/haylen) apps plays one queue of items for the whole app, such as the tracks of a music app or the episodes of a podcast app, and shows it in the now-playing controls of the system, such as the lock screen and the control center of iPhones, the media notification of Android, the media controls of Windows, the MPRIS players of Linux desktops and the media hub of browsers. Remote items and files of the app play through the player of the platform, which streams, buffers, caches and moves to the next item without a gap, without the engine and while the app is in the background. Sounds of the package play through the mixer of the app. The media keys of keyboards, the buttons of headsets and remotes, cars and watches reach the app as commands, and the media library of the app reaches Android Auto, Wear OS and the assistant. Its Lua API is the same on every platform.

| Platform | Native part | Player of the platform | Controls |
| --- | --- | --- | --- |
| iOS and iPadOS | `apple/` | `AVQueuePlayer` of AVFoundation. | The lock screen, the control center, the Dynamic Island, headsets and CarPlay, through the info center and the remote commands of MediaPlayer. |
| tvOS | `apple/` | `AVQueuePlayer`. | The now-playing screen of the Apple TV and the play and pause button of remotes. |
| visionOS | `apple/` | `AVQueuePlayer`. | The now-playing controls of Apple Vision Pro. |
| macOS and Mac Catalyst | `apple/` in the app | `AVQueuePlayer`. | The now-playing item of the control center and of the menu bar, and the media keys. |
| Android | The library module in `android/` | ExoPlayer of Media3, with a disk cache of `cacheSize` bytes. | The media notification of the shade and the lock screen, headsets, Bluetooth devices, Android Auto, Wear OS and the assistant, through a `MediaLibraryService` of Media3. |
| Web | `web/audio-player.js` | Two `Audio` elements of the page, with the HTTP cache of the browser. | The media hub of the browser and the lock screen of phones, through the Media Session API. |
| Windows | The engine part of `engine/`, C++ | `MediaPlayer` of the Windows Runtime with a `MediaPlaybackList`. | The media flyout of the volume and of the lock screen, through the system media transport controls of the player. |
| Linux | The engine part of `engine/`, C++ | None, the mixer plays every item. | The MPRIS interface on the session bus, which GNOME, KDE Plasma and the other desktops show. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path audio-player --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins:

```json
{
    "plugins": {
        "audio-player": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "audio-player"
        }
    }
}
```

Without `--reference`, the command copies the plugin into `plugins/audio-player/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

| Parameter | Platforms | Default | Meaning |
| --- | --- | --- | --- |
| `channelName` | Android | `'Playback'` | The name of the notification channel of the media notification, which the person sees in the settings of the app. |
| `cacheSize` | Android | `268435456` | The bytes of the disk cache of remote items, 256 MiB, which drops the items that played longest ago first. |
| `libraryWait` | Android | `4` | The seconds that a car, a watch or the assistant waits for the Lua library of the app to answer a folder that the plugin did not keep yet. |

## Setup

- **Apple platforms.** The plugin links `AVFoundation.framework` and `MediaPlayer.framework`, and adds the mode `audio` to `UIBackgroundModes` of the `Info.plist` on iOS, tvOS and visionOS. An app of the plugin sets `audio.session` of its `haylen.json` to `playback`, the only category that iOS and tvOS play in the background and show on the lock screen.
- **Android.** The manifest of the module declares the service `com.haylen.plugins.audioplayer.AudioPlayerService`, a `MediaLibraryService` of Media3 of the type `mediaPlayback`, with the permissions `FOREGROUND_SERVICE`, `FOREGROUND_SERVICE_MEDIA_PLAYBACK` and `WAKE_LOCK`, which Android grants at install, and the plugin declares the use `media` of Android Auto through the contribution `android.automotiveUses`, which the Android backend joins with the uses of the other plugins of the app, such as the templates of the Car Display plugin, into the one car description of the app. The service is exported, since cars, watches and the assistant bind to it, and Media3 checks each caller. The media notification needs no `POST_NOTIFICATIONS`, since Android exempts the notifications of a media session from it. Google Play asks apps with a foreground service to declare its type in the Play Console.
- **Web.** Nothing. A remote item plays only from an address that allows the page to read it, and a browser starts sound only after a gesture of the person, as [errors](#errors) describes.
- **Windows and Linux.** The `engine` part of `plugin.json` names the CMake project of `engine/`, a plugin of the plugin contract of the engine, which the tooling builds against the desktop SDK of the engine. It links `windowsapp` on Windows and GIO through `pkg-config` on Linux. Every app of the plugin links it in, and the desktop player loads it as a library. On Windows the queue plays on while the app restarts, and the next app finds it as it starts. On Linux the controls of the app leave the desktop when it ends, since its mixer ends with it. An app that another app embeds has a player of its own, which ends with it.

```json
{
    "audio": {"session": "playback"},
    "plugins": {
        "audio-player": {"git": "https://github.com/haylen-org/haylen-plugins", "ref": "main", "path": "audio-player"}
    }
}
```

## Items

An item is a table with the media it plays and what the controls show.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | string | none | The id of the item, which the library and the controllers name it by. |
| `title`, `artist`, `album` | string | `''` | The texts that the controls show. |
| `duration` | number | `0` | The length in seconds before the player reads it. The value `0` is a length that is not known yet. |
| `artwork` | string | none | The bytes of a PNG or JPEG image, such as what `assets.bytes` returns. |
| `artworkUrl` | string | none | The `http` or `https` address of the artwork, which the native part downloads. |
| `url` | string | none | The `http` or `https` address of a remote item. |
| `file` | string | none | The path of a file of the storage of the app, relative to `storage.root()`, such as a downloaded episode, which streams from the disk whatever its length. |
| `sound` | string | none | The path of a sound of the package, relative to `content/`. |

Each item names exactly one of `url`, `file` and `sound`. The player of an item follows from its media:

| Media | Player |
| --- | --- |
| `sound` | The mixer of the app on every platform, which reads the package. |
| `url` | The player of the platform, or the mixer on Linux and where the plugin has no native part, such as the desktop player of macOS. |
| `file` | The player of the platform, or the mixer on Linux, on the web, whose page reaches no file of the storage, and where the plugin has no native part. |

One queue holds the items of one player, since the player of the platform moves from item to item without a gap and the mixer plays only its own voices. A queue whose items need both players fails with a sentence that names the first item of the other player. The mixer plays each item on the bus of `audioPlayer.setBus`, starts the next one at the frame after the current one ended, and raises the pitch with the speed. The mixer ends with the app, also when the app restarts, and so do the controls of the system that show it, while the player of the platform plays its queue on.

## Playing in the background

| Platform | What the plugin declares | What happens |
| --- | --- | --- |
| iOS, iPadOS, tvOS and visionOS | The mode `audio` of `UIBackgroundModes` in the `Info.plist`. | While the queue plays, the module holds a `playback` session request of `haylen.audio`, UIKit lets the app run, and the player of the platform and the output of the engine play on. |
| Mac Catalyst and macOS | Nothing. | A Mac app keeps running in the background and plays on. |
| Android | The service of the type `mediaPlayback`. | While the queue plays, Media3 keeps the service in the foreground with the media notification, so Android neither freezes nor ends the app. ExoPlayer plays on even while the engine halts, and the queue of a car plays without a window. |
| Web | Nothing. | A hidden page keeps playing its `Audio` elements and the frames of the app from timers. |
| Windows and Linux | Nothing. | A desktop app keeps running in the background and plays on. |

The engine owns the audio focus. While the player of the platform plays, the module asks the session of the engine to yield the mixer of the app as `audioPlayer.setYield` says, and holds the session while the queue plays.

The queue of the mixer moves on with the frames of the app, which halt in the background by default, so an app that plays sounds of its package there sets `lifecycle.halt` of its `haylen.json` to `"never"`, as the sample does. The player of the platform needs no such option.

When the system gives the sound to a call or to another app, the module pauses the queue, so the controls show it paused, and plays it again once the interruption ends. A person who pauses or stops the queue meanwhile keeps it paused. A play during the interruption, from the controls of the system or from the app, asks the system for the sound with `audio.endInterruptionAsync`, also in the background, so the music comes back after another app took it for good. When the system keeps the sound, such as during a call, the queue pauses again and waits for the end of the interruption.

## Lua API

```lua
local audioPlayer = require('audio-player')
```

Every function that ends in `Async` returns a promise of `haylen.spawn` or of a call of `haylen.bridge`, which resolves `true` once the player took the change and takes the options `owner` and `cancel`. It rejects with the code `cancelled` when its cancellation came first. Indexes count from 1.

| Function | Returns | Section |
| --- | --- | --- |
| `audioPlayer.setQueueAsync(items, options)` | promise | [The queue](#the-queue) |
| `audioPlayer.addAsync(items, options)` | promise | [The queue](#the-queue) |
| `audioPlayer.removeAsync(index, options)` | promise | [The queue](#the-queue) |
| `audioPlayer.moveAsync(from, to, options)` | promise | [The queue](#the-queue) |
| `audioPlayer.queue()` | list of items | [The queue](#the-queue) |
| `audioPlayer.playAsync(options)` | promise | [Playback](#playback) |
| `audioPlayer.pauseAsync(options)` | promise | [Playback](#playback) |
| `audioPlayer.stopAsync(options)` | promise | [Playback](#playback) |
| `audioPlayer.seekAsync(position, options)` | promise | [Playback](#playback) |
| `audioPlayer.skipToAsync(index, options)` | promise | [Playback](#playback) |
| `audioPlayer.nextAsync(options)` | promise | [Playback](#playback) |
| `audioPlayer.previousAsync(options)` | promise | [Playback](#playback) |
| `audioPlayer.setRateAsync(rate, options)` | promise | [Playback](#playback) |
| `audioPlayer.setRepeatAsync(mode, options)` | promise | [Playback](#playback) |
| `audioPlayer.setShuffleAsync(shuffle, options)` | promise | [Playback](#playback) |
| `audioPlayer.setYield(mode)` | nothing | [Playback](#playback) |
| `audioPlayer.setBus(bus)` | nothing | [Playback](#playback) |
| `audioPlayer.state()` | table | [Playback](#playback) |
| `audioPlayer.addLibrary(library, options)` | `Connection` | [The library](#the-library) |
| `audioPlayer.childrenAsync(id, options)` | promise | [The library](#the-library) |
| `audioPlayer.searchAsync(query, options)` | promise | [The library](#the-library) |
| `audioPlayer.refreshLibrary(id)` | nothing | [The library](#the-library) |
| `audioPlayer.playFromLibraryAsync(parent, id, options)` | promise | [The library](#the-library) |
| `audioPlayer.on(event, listener, options)` | `Connection` | [Events](#events) |

### The queue

`audioPlayer.setQueueAsync(items, options)` plays a new queue in place of the one that plays, from the item at `options.index`, `1` by default, and the seconds of `options.position`, `0` by default, and plays it at once unless `options.play` is `false`. An empty list clears the queue and leaves the controls of the system. `audioPlayer.addAsync(items, options)` adds items before the item at `options.index`, at the end by default, and fails when they need the other player. `audioPlayer.removeAsync(index)` removes an item, and removing the item that plays plays the one that takes its place. `audioPlayer.moveAsync(from, to)` moves an item, with both indexes counted before the move. `audioPlayer.queue()` returns a new list of the items in the order of the queue.

```lua
local audioPlayer = require('audio-player')
local haylen = require('haylen')

haylen.spawn(function()
    audioPlayer.setQueueAsync({
        {id = 'intro', title = 'Intro', artist = 'The island band', sound = 'audio/intro.ogg'},
        {id = 'harbor', title = 'Harbor', artist = 'The island band', sound = 'audio/harbor.ogg'},
    }, {index = 1}):await()
    audioPlayer.addAsync({{id = 'reef', title = 'Reef', sound = 'audio/reef.ogg'}}):await()
end, {owner = scene})
```

### Playback

`playAsync`, `pauseAsync` and `stopAsync` play, pause and stop the queue, where a stop goes back to the start of the current item and leaves the controls showing that nothing plays. `seekAsync(position)` moves the current item to the seconds of `position`. `skipToAsync(index, {position})` plays another item and keeps whether the queue plays. `nextAsync` goes to the next item, and `previousAsync` to the item before, or to the start of the current item once it played 3 seconds, as the players of every platform do. `setRateAsync(rate)` sets the speed from `0.25` to `4`, where the player of the platform keeps the pitch and the mixer raises it. `setRepeatAsync(mode)` takes `'off'`, `'one'` or `'all'`, and `setShuffleAsync(shuffle)` plays the items in a random order that keeps the current item. The queue keeps its speed, its repeat and its shuffle when a new queue plays through the other player, and an app may set them before its first queue.

`audioPlayer.setYield(mode)` sets how the mixer of the app yields while the player of the platform plays: `'duck'` lowers it, which is the default, `'pause'` holds it and `'none'` keeps it as it is. `audioPlayer.setBus(bus)` names the bus of the mixer that its items play on, `'music'` by default, and moves the item that plays to it.

`audioPlayer.state()` returns a new table:

| Key | Type | Meaning |
| --- | --- | --- |
| `state` | string | `'idle'` without a queue, `'playing'`, `'paused'`, which a stop also leaves, or `'ended'` once the last item ended. |
| `buffering` | boolean | Whether the player waits for data. |
| `index`, `item` | integer, table | The current item and its index, or `nil` without one. |
| `count` | integer | The items of the queue. |
| `position`, `duration`, `buffered` | number | Seconds of the current item, where `buffered` is how far the player holds data. |
| `rate` | number | The speed. |
| `repeat` | string | `'off'`, `'one'` or `'all'`. |
| `shuffle` | boolean | Whether the queue plays in a random order. |
| `player` | string | `'platform'`, `'mixer'` or `'none'`. |

### The library

`audioPlayer.addLibrary(library, {owner})` adds the media library of the app, which Android Auto, Wear OS and the assistant browse and play from, and returns a `Connection` that removes it, as the end of its owner does. A later call replaces it. The table `library` holds the `root` node, the function `children(id)`, which returns the nodes of a folder or a promise of them, and may hold `search(query)`, which returns the items that match or a promise of them. A node is an item with `browsable` and `subtitle` besides the keys of an item, and a node without media is a folder.

`audioPlayer.childrenAsync(id)` and `audioPlayer.searchAsync(query)` return a promise of the nodes of a folder or of a search, through the same functions, such as for the list templates of CarPlay that the Car Display plugin draws. `audioPlayer.refreshLibrary(id)` tells the cars and watches that list a folder that its nodes changed. `audioPlayer.playFromLibraryAsync(parent, id)` plays the items of a folder from the item `id`, as a car does when the person picks an item.

```lua
local audioPlayer = require('audio-player')

audioPlayer.addLibrary({
    root = {id = 'root', title = 'Music', browsable = true},
    children = function(id)
        if id == 'root' then
            return {{id = 'tides', title = 'Tides', browsable = true}}
        end
        return {{id = 'harbor', title = 'Harbor', url = 'https://example.com/harbor.mp3'}}
    end,
})
```

A car that starts the app without a window asks the service for a folder before Lua runs. The service holds the engine, so the app starts without a window, and the folder waits up to 30 seconds for the app to call `audioPlayer.addLibrary`. Add the library in `source/main.lua` before the app pushes its first scene and loads anything from the network. An app without a window is in the background, where the engine halts the scenes by default, so a library that a scene adds may come only once a window opens, which is too late for the car. From then on a folder waits `libraryWait` seconds for the answer of its `children` function, and an empty folder shows after that until the app refreshes it. The function `haylen.launchReason()` returns `'mediaBrowser'` in such a start, so an app can leave the choice of what plays to the car.

### Events

`audioPlayer.on(event, listener, {owner})` calls `listener(payload)` for each event and returns a `Connection`.

| Event | When | Payload |
| --- | --- | --- |
| `stateChanged` | The state of the queue changed. | `{state}` |
| `bufferingChanged` | The player started or stopped waiting for data. | `{buffering}` |
| `itemChanged` | Another item became the current one, or the current item moved to another index. | `{index, item}`, both `nil` without one |
| `queueChanged` | The items of the queue changed, also when a car set them. | `{count}` |
| `progress` | Twice a second while an item plays. | `{position, duration, buffered}` |
| `failed` | An item did not play. | `{index, code, message}` |
| `command` | A control of the system, a media key, the button of a headset or a remote, a car or a watch asked for a change, which the module already applied to the queue. | `{command}` with `'play'`, `'pause'`, `'togglePlayPause'`, `'stop'`, `'next'`, `'previous'`, `'seek'` with `position`, `'skipTo'` with `index` and `position`, `'setRate'` with `rate`, `'setRepeat'` with `repeat`, `'setShuffle'` with `shuffle` or `'playFromLibrary'` with `ids`, `index` and `position` |

```lua
audioPlayer.on('itemChanged', function(event)
    print(event.item and ('Now playing ' .. event.item.title .. '.') or 'Nothing plays.')
end, {owner = scene})
```

## Errors

A wrong argument raises a sentence at the call, such as `The function "audioPlayer.setRateAsync" takes a speed from 0.25 to 4, not 9.`, `Item 2 of "audioPlayer.setQueueAsync" names exactly one of "url", "file" and "sound".` or `Unknown option "<key>".`. A promise rejects with `{code, message}`:

| Code | When |
| --- | --- |
| `cancelled` | The cancellation of the call came first. |
| `invalidParams` | The native part refused a value of the call, such as an item without media. |
| `failed` | The player of the platform did not take the call, or the library did not answer it, with the sentence that says why. |

The event `failed` tells of an item that did not play, with the code `failed` and the sentence of the player, such as an address that did not answer or media that the player does not decode. On the web it carries the code `denied` when the browser refused to start sound before a gesture of the person, and the app plays again from a button.

## Sample

The app in `sample/` references the plugin with `"path": ".."`. It plays a queue of two tracks of the sample through the mixer, shows it in the controls with the artwork of the sample, lists it in the library and logs every event and command. Its buttons play, pause, skip, seek, repeat, shuffle and stop the queue, add, move and remove its tracks, set its speed, its bus and how the mixer yields, and list, search, play and change the library. The button "Play over the mixer" plays a tone through the mixer, plays a file through the player of the platform over it and logs how loud the mix is before, under and after the file.

```sh
haylen app run sample --target macos
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
```

Its build profiles make the sample for the other devices of Android: `watch` builds a Wear OS app, whose whole page scrolls with the crown and which logs the ambient mode, and `car` builds an app of Android Automotive OS, whose media center lists the library.

```sh
haylen app run sample --target android --profile watch
haylen app run sample --target android --profile car
```

The UI tests in `sample/ui-tests/` check the queue and its controls, change the queue while it plays, play a track from the library, `MixerTests` checks that the mixer falls to a quarter under the player of the platform and comes back, `LibraryTests` browses and plays the library while the app is closed, as a car does, and `WatchTests` turns the crown of a watch and dims it to its ambient mode, for which the always-on screen of the watch must be on.

```sh
haylen app test sample --target ios-simulator
haylen app test sample --target android
haylen app test sample --target android --profile car --ui-test LibraryTests
haylen app test sample --target android --profile watch --ui-test WatchTests
```

## Native API

Indexes count from 0 in the native API, and `-1` is no item.

| Method | Params | Answer |
| --- | --- | --- |
| `audio-player.attach` | `{}` | `{library, items, status}`, what the player of the platform plays as the app starts |
| `audio-player.setQueue` | `{items, index, position, play}` | `null` |
| `audio-player.add` | `{items, index}` | `null` |
| `audio-player.remove`, `move` | `{index}`, `{from, to}` | `null` |
| `audio-player.play`, `pause`, `stop`, `next`, `previous` | `{}` | `null` |
| `audio-player.seek`, `skipTo` | `{position}`, `{index, position}` | `null` |
| `audio-player.setRate`, `setRepeat`, `setShuffle` | `{rate}`, `{repeat}`, `{shuffle}` | `null` |

A native item is `{id, title, artist, album, duration, artwork, artworkUrl, url, file}`, with the artwork as a byte buffer and `file` as an absolute path. The Lua module sends `audio-player.showMixer` with `{state, index, count, position, duration, rate, repeat, shuffle, item}` and `audio-player.hideMixer` while the mixer plays, and on Android `audio-player.setLibrary`, `answerLibrary` and `refreshLibrary`.

| Event | Payload |
| --- | --- |
| `audio-player.status` | `{state, buffering, index, position, duration, rate, repeat, shuffle}` |
| `audio-player.progress` | `{position, duration, buffered}` |
| `audio-player.failed` | `{index, code, message}` |
| `audio-player.command` | `{command}` with the fields of the command |
| `audio-player.queue` | `{items}`, the queue that a car set |
| `audio-player.libraryRequested` | `{request, parent}` or `{request, query}` |

## License

MIT, like Haylen.
