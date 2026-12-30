# 🎙️ Device Microphone

The Device Microphone plugin for [Haylen](https://github.com/haylen-org/haylen) apps records the microphone of the device as mono samples into an audio stream, which plays as a voice of `haylen.audio` and gives its newest samples to Lua, such as for a level meter or speech recognition. It owns the permission `microphone`, which the app checks and asks for with `deviceMicrophone.permissionAsync()` and `deviceMicrophone.requestPermissionAsync()` of the plugin, which the [Permissions plugin](../system-permissions) answers. Its Lua API is the same on every platform, and a platform that cannot serve a call answers why.

| Platform | Native part | Input |
| --- | --- | --- |
| iPhone, iPad, Mac Catalyst, visionOS and macOS app | `apple/`, Swift | The input of AVAudioEngine, converted with AVAudioConverter. On iPhones, iPads and visionOS the audio session records while the microphone runs and mixes with the sound of the app. |
| tvOS | `apple/`, Swift | From tvOS 17, the microphone of an iPhone or an iPad that the person connects in the picker of the Continuity Camera, which the plugin shows while the Apple TV has no input. |
| Android | The library module in `android/` | `AudioRecord` with floats at the rate the app asks for. |
| Web | `web/device-microphone.js` and `web/microphone-worklet.js` | `getUserMedia` through an audio worklet, on secure pages. The browser converts the input to the rate of its audio context. |
| macOS desktop player | The engine part of `engine/`, Objective-C++ | The input of AVAudioEngine, asked for in the name of the app that started the player, such as the terminal. |
| Windows | The engine part of `engine/`, C++ | WASAPI in shared mode, which converts the default input to the rate the app asks for. |
| Linux | The engine part of `engine/`, C++ | The `default` capture device of ALSA, whose plug layer converts the input. |

## Installation

The plugin depends on the [`system-permissions`](../system-permissions) plugin, which answers its permission, so the app lists both:

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path system-permissions --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path device-microphone --reference --app my-app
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
        "device-microphone": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "device-microphone"
        }
    }
}
```

Without `--reference`, the commands copy the plugins into `plugins/system-permissions/` and `plugins/device-microphone/` of the app instead. A parameter that the entry leaves out takes its default from `plugin.json`, so the app follows the defaults of newer versions of the plugin. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `microphoneUsage` | string | `"The app listens to the microphone."` | The `NSMicrophoneUsageDescription` of iOS, iPadOS, Mac Catalyst, tvOS, visionOS and macOS, which the prompt of the microphone shows. |
| `macEntitlement` | boolean | `true` | Whether the macOS app signs with the entitlement `com.apple.security.device.audio-input`, without which the hardened runtime gives it no microphone. It has a value on macOS alone. |

## Setup

- **Apple platforms.** The plugin gives the `Info.plist` its `NSMicrophoneUsageDescription` from the parameter `microphoneUsage`, without which the system shows no prompt, and the permission and the calls that need it fail with the code `unsupported` and `data.missing`. The macOS app signs with the entitlement `com.apple.security.device.audio-input` of the hardened runtime while `macEntitlement` is `true`. It links `AVFoundation.framework`.
- **Android.** The manifest of the module declares `android.permission.RECORD_AUDIO`, which Android asks the person for, and the feature `android.hardware.microphone` as not required, so devices without a microphone still install the app.
- **Web.** The page needs a secure context, `https` or `localhost`, a permissions policy that allows `microphone` and the API `AudioWorkletNode`. A browser starts an audio context only after a gesture of the person, such as the tap that started the recording, and keeps it silent until then.
- **Windows, Linux and the desktop player.** The `engine` part of `plugin.json` names the CMake project of `engine/` for macOS, Windows and Linux, a plugin of the plugin contract of the engine, which the tooling builds with CMake against the installed SDK of the engine, whose target `haylen::native` gives it the C headers of the plugin contract and nlohmann/json. Every app of the plugin on those platforms links it in, and the desktop player loads it as a library. It joins every engine of the app and answers the methods of the plugin wherever no Swift part answers them, so it serves the desktop player, Windows and Linux. Linux records through the library of ALSA, `libasound.so.2`, which every desktop distribution ships and which the plugin opens while the app runs, so the build needs no package of it and the `.deb` of the app recommends it.

## Lua API

```lua
local deviceMicrophone = require('device-microphone')
```

Every function that talks to the native part returns a promise of a call of `haylen.bridge`, whose `await` inside a coroutine gives the answer, or `nil`, the message and a failure with `code`, `message` and `data`. A start asks for the permission `microphone` where the app does not hold it yet, the way `deviceMicrophone.requestPermissionAsync()` does. The Lua API of every app that starts stops a recording that an earlier app left running, and on the desktops a recording ends with its app, while its stream stays for the next one.

The events of the plugin reach `deviceMicrophone.on(event, listener, options)`, which raises `The plugin "device-microphone" has no event "<event>". Its only event is "stopped".` for any other name.

### deviceMicrophone.supported()

Whether the native part of the plugin runs on this platform. Without it every call fails with the code `noHandler`.

### deviceMicrophone.startAsync(options)

Starts the microphone and gives `{sampleRate, channels, stream}`, with one channel and the name of the audio stream. A recording that runs stops first, and the recording stops with the app that started it, also when the app restarts. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sampleRate` | integer | `48000` | The rate of the samples in hertz, from 8000 to 192000, such as 16000 for speech. The plugin converts the input of the device to it. |
| `owner` | table or userdata | none | The owner whose end stops the microphone, such as a scene. Without it the microphone runs until `deviceMicrophone.stopAsync()`. |

An unknown key raises `Unknown option "<key>".`, another rate raises `The option "sampleRate" of "deviceMicrophone.startAsync" is an integer of hertz from 8000 to 192000.`, and an owner that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`.

```lua
local deviceMicrophone = require('device-microphone')
local haylen = require('haylen')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        haylen.spawn(function()
            local started, message = deviceMicrophone.startAsync({sampleRate = 16000, owner = self}):await()
            print(started and 'Recording at ' .. started.sampleRate .. ' Hz.' or message)
        end, {owner = self})
    end,
})
```

### deviceMicrophone.stopAsync()

Stops the microphone. A microphone that does not run stops nothing, and the call still answers.

### deviceMicrophone.stream()

Returns the audio stream of `haylen.bridge` of the last start, or `nil` until the native part opened it. A stream keeps the rate it opened with and outlives the app, so each rate has a stream of its own, named after it, such as `microphone-48000`. The method `stream:play(options)` plays it as a voice, and `stream:read(buffer)` copies its newest samples into a float buffer of `haylen.collections`.

```lua
local deviceMicrophone = require('device-microphone')

local function playBack()
    local stream = deviceMicrophone.stream()
    return stream and stream:play({bus = 'sfx', volume = 0.8})
end
```

### deviceMicrophone.level()

Returns the level of the newest samples, up to 1024 of them, as two numbers from 0 to 1: the root mean square and the peak. Both are 0 while no stream exists or nothing arrived. It reads the stream into a buffer that the module keeps, so it allocates nothing and suits a meter that draws every frame.

```lua
local deviceMicrophone = require('device-microphone')
local scene = require('haylen.scene')

scene.push({
    update = function(self)
        local rms, peak = deviceMicrophone.level()
        self.loud = rms > 0.1 or peak > 0.8
    end,
})
```

### deviceMicrophone.on('stopped', listener, options)

Calls `listener({message, code})` when the recording stops by itself while it runs, such as when a headset is plugged in or out or the person unplugs the microphone, with the code `microphoneFailed`, and returns the connection of the listener, whose `disconnect()` stops it. The table `options` takes `owner`.

```lua
local deviceMicrophone = require('device-microphone')

deviceMicrophone.on('stopped', function(stopped)
    print('The microphone stopped: ' .. stopped.message)
end)
```

### deviceMicrophone.permissionAsync()

Returns a promise of a call of `haylen.bridge` whose `await` gives the state of the permission `microphone`, as far as the platform tells it, without asking the person: `'granted'`, `'prompt'`, `'denied'` or `'unknown'`. The [Permissions plugin](../system-permissions) asks the native part of the plugin for it through the method `device-microphone.permission`. A platform without the capability fails the call with the code `unsupported` and the reason, a project that lacks a requirement adds `data.missing`, and a platform without the native part fails it with `noHandler`, as every call of the plugin. Like every bridge call, a failure that nothing awaits stops the app. The name is optional, since the plugin owns one permission, and another name raises `The plugin "device-microphone" owns no permission "<name>". It owns "microphone".`. The table [What each platform answers](#what-each-platform-answers) lists the states of each platform.

```lua
local async = require('async')
local deviceMicrophone = require('device-microphone')

async.spawn(function()
    local state, _, failure = deviceMicrophone.permissionAsync():await()
    if state == 'prompt' then
        print('The app explains why it wants the microphone before it asks.')
    elseif not state then
        print(failure.code .. ': ' .. failure.message)
    end
end)
```

### deviceMicrophone.requestPermissionAsync()

Asks the person for the permission `microphone` with the prompt of the system and returns a promise of a call of `haylen.bridge` whose `await` gives the state that the person left. The prompt shows only while the state is `'prompt'`, so a permission that the app holds answers `'granted'` at once and one that the person refused answers `'denied'` without a prompt. A project that lacks what the prompt needs, such as the usage description of the `Info.plist` or the permission of the Android manifest, and a platform without the capability fail the call with the code `unsupported` and the reason, with `data.missing` for what the project lacks, which the log tells once with how to add it. Like every bridge call, a failure that nothing awaits stops the app.

A call of the plugin that needs the microphone asks for the permission the same way first. A call that the person refused fails with the code `denied` and the sentence `The person has not allowed the microphone. Ask for it with "deviceMicrophone.requestPermissionAsync('microphone')", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.`, and a call whose request ended without the prompt of the system fails with the code `denied` and the sentence `The system did not show its prompt for the microphone, so the app does not hold it yet. Ask for it again later with "deviceMicrophone.requestPermissionAsync('microphone')".`.

```lua
local async = require('async')
local deviceMicrophone = require('device-microphone')

async.spawn(function()
    local state, _, failure = deviceMicrophone.requestPermissionAsync():await()
    print(state and 'The microphone is ' .. state .. '.' or failure.code .. ': ' .. failure.message)
end)
```

## Errors

| Code | Message | When |
| --- | --- | --- |
| `denied` | One of the two refusal sentences of [`deviceMicrophone.requestPermissionAsync()`](#devicemicrophonerequestpermissionasync). | The person refused the microphone. |
| `unsupported` | The reason, such as `Apple TV gives apps a microphone from tvOS 17 on.` or `This device has no microphone.`, with `data.missing` for a requirement that the project or the system lacks. | The platform or the device has no microphone for the app. |
| `microphoneFailed` | The reason of the system, such as `The microphone cannot record mono samples at <rate> Hz.` | The microphone did not start, or stopped while it ran. |
| `cancelled` | `The person closed the picker of the Continuity Camera without a device.` or `The microphone stopped or started again before this start ended.` | The person closed the picker of tvOS, or a `deviceMicrophone.stopAsync()` or another `deviceMicrophone.startAsync()` came while a start still waited for the permission or the microphone, on Apple platforms, Android and the web. |

## Native API

| Method or event | Params or payload | Answer |
| --- | --- | --- |
| `device-microphone.start` | `{sampleRate}` | `{sampleRate, channels, stream}` |
| `device-microphone.stop` | `{}` | `null` |
| `device-microphone.permission`, `device-microphone.requestPermission` | `{name}` | The name of the state, or a failure with the code `unsupported`, the reason and `data.missing`, which the System Permissions plugin answers for the permission that the native part adds on Apple platforms, Android and the web, and the engine part answers on desktops |
| `device-microphone.stopped` (event) | `{message, code}` | |

The audio stream is `microphone-<sampleRate>`, with one channel of 32-bit floats and room for one second.

## What each platform answers

| Platform | `deviceMicrophone.permissionAsync()` | Notes |
| --- | --- | --- |
| iPhone, iPad, Mac Catalyst, macOS app, visionOS | The authorization of AVFoundation: `prompt` before the first prompt, then `granted` or `denied`. | |
| tvOS | The authorization of AVFoundation from tvOS 17, and `unsupported` before. | The simulator of tvOS records the input of the Mac that runs it. It takes no Continuity Camera, so a start there without an input of the Mac fails with `unsupported`. |
| Android | `granted`, `prompt`, or `denied` once Android no longer shows the prompt. | A device without a microphone fails a start with `unsupported` before it asks, and a rate that the device does not record fails with `microphoneFailed`. |
| Web | The state of the Permissions API, or `unknown` where the browser tells nothing before it asks. | A page that is not secure, or whose policy does not allow the microphone, fails the permission and the calls with the code `unsupported` and `data.missing`. |
| macOS desktop player | The authorization of AVFoundation for the app that started the player. | |
| Windows | The setting of the privacy of the microphone through `AppCapability`: `granted`, `prompt`, `denied`, or `unknown` on a Windows without that API. | |
| Linux | `granted`, since Linux gates no microphone of an app outside a sandbox. | A system without a capture device fails a start with `unsupported`, and one without `libasound.so.2` also with that name in `data.missing`. |

## Platforms without the plugin

Every platform of Haylen has a native part. Apple TV before tvOS 17 gives apps no microphone, so a start there fails with the code `unsupported` and that reason. An embedded app has no audio streams, so a start in one fails with `unsupported` too.

## Sample

The app in `sample/` references the plugin with `"path": ".."` and has a button for every call, with the level of the microphone in two bars, a voice that plays the recording back and the answer of each call:

```sh
haylen app run sample
haylen app run sample --target macos
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
```

The UI tests in `sample/ui-tests` answer the prompt or the dialog of the microphone, record at 16000 and 48000 Hz, check on a device that the level of the room rises above zero, play the recording back and stop. The iOS simulator records through the microphone of the Mac, which the Mac guards with a prompt of its own, so the iOS test runs on a device. On the web they refuse and then allow the microphone that the headless browser simulates, and its level follows the beeps. They run on the emulator, devices and in a headless browser:

```sh
haylen app test sample --target ios-simulator
haylen app test sample --target android
haylen app test sample --target web
haylen app test sample --target ios --device <name or UDID>
```

## License

MIT, like Haylen.
