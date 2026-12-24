# 🎧 Audio SOFA

The Audio SOFA plugin for [Haylen](https://github.com/haylen-org/haylen) apps loads the measured responses of the ears of a head from SOFA files, the format of the AES69 standard that labs and people use to share the impulse responses of a head, and gives them to the binaural voices of the mixer. A `.sofa` file of the content of an app loads with `assets.load` as the asset type `audio-sofa.hrtfSet`, like any other asset, and `audioSofa.use` makes the positional voices that start playing binaural from then on play through it. The engine part reads the files with [libmysofa](https://github.com/hoene/libmysofa) on every platform, so the plugin has one Lua API and one native part everywhere.

| Platform | Native part | What it does |
| --- | --- | --- |
| iOS, Mac Catalyst, tvOS, visionOS, macOS, Android, Web, Windows and Linux | The engine part of `engine/`, C++ | Reads each `.sofa` file of the content, resamples its responses to the rate of the audio and hands them to the mixer when the app uses the set. |

## Installation

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path audio-sofa --reference --app my-app
```

The command lists the plugin in the `plugins` section of the `haylen.json` of the app as a reference to its folder in the repository of the Haylen plugins:

```json
{
    "plugins": {
        "audio-sofa": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "audio-sofa"
        }
    }
}
```

Without `--reference`, the command copies the plugin into `plugins/audio-sofa/` of the app instead. To stay on one version of the plugin, the app names a commit in `ref` instead of the branch `main`.

## Parameters

The plugin has no parameters.

## Setup

- **Every platform.** The `engine` part of `plugin.json` names the CMake project of `engine/`, a plugin of the plugin contract of the engine, which the tooling builds with CMake against the SDK of the engine for each target. Every app of the plugin links it in, and the desktop player loads it as a library. It adds the asset type `audio-sofa.hrtfSet` for the extension `.sofa` to the registry `haylen.assets.Types` and the type `audio-sofa.HrtfSet` of the values it hands out to `haylen.core.Types`, and gives a set to the mixer through `haylen.audio.Mixer`.
- **libmysofa and zlib.** The project builds libmysofa and the inflation of zlib from their release archives, which it downloads once and checks by their SHA-256. The engine already links a zlib with the plain names of its functions, so this zlib and libmysofa compile with `Z_PREFIX`, which gives every function of zlib the prefix `z_`, so the two never meet in the link of an app.
- **The files.** A set is a SOFA file of the convention `SimpleFreeFieldHRIR`, with two receivers, the left ear and then the right one, and its delays in `Data.Delay` or inside its responses. The plugin reads a file of at most 64 MiB, resamples its responses to the rate of the audio of the app when the file has another rate and bakes its delays into its responses. A set that the engine refuses, such as one with longer responses or more directions than a set of the engine holds, fails `audioSofa.use` with the sentence of the engine.

## Lua API

```lua
local audioSofa = require('audio-sofa')
```

### audioSofa.assetType

The name of the asset type of the plugin, `'audio-sofa.hrtfSet'`. The function `assets.load` finds it by the extension `.sofa`, and takes it as its second argument for a file with another extension.

```lua
local assets = require('haylen.assets')
local audioSofa = require('audio-sofa')

local head = assets.load('heads/measured.bin', audioSofa.assetType)
print(head.type)
```

### audioSofa.use(asset)

Gives the binaural voices that start playing from then on the responses of the set that `asset` holds, while the voices that play keep theirs. The function `audio.setHrtfSet(nil)` goes back to the head that the engine generates. A value that is not an asset of the type `audio-sofa.hrtfSet` raises `The function "audioSofa.use" takes an asset of the type "audio-sofa.hrtfSet", such as assets.load('heads/listener.sofa').`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')
local audioSofa = require('audio-sofa')

local head = assets.load('heads/listener.sofa')
audioSofa.use(head)

local bell = assets.load('audio/bell.ogg')
audio.play(bell, {position = {2, 0, -1}, panningModel = 'hrtf'})
```

### The value of an asset

The property `value` of a loaded asset is the set that it holds, a value of the type `audio-sofa.HrtfSet`.

| Member | Type | Meaning |
| --- | --- | --- |
| `sampleRate` | integer | The sample rate of the responses in hertz, which is the rate of the audio of the app. |
| `length` | integer | The samples of each response of an ear. |
| `directionCount` | integer | The directions around the head that the set measures. |
| `use()` | method | Gives the set to the binaural voices, as `audioSofa.use` does. |

```lua
local assets = require('haylen.assets')

local head = assets.load('heads/listener.sofa')
print(head.value.sampleRate, head.value.length, head.value.directionCount)
```

### Errors

A file that the plugin cannot read fails its load, and `assets.load` raises, or the promise of `assets.loadAsync` rejects, with one of these sentences:

- A damaged file or another format: `The file "<path>" is no SOFA file or is damaged. Save it again as a SOFA file of the convention "SimpleFreeFieldHRIR".`
- A SOFA file of another convention, or one whose ears, listener or emitter do not lie as the convention says: `The file "<path>" holds no set of head responses that the plugin reads. Save it as a SOFA file of the convention "SimpleFreeFieldHRIR", with the impulse responses of the two ears for each direction.`
- A file with another count of receivers than two: `The file "<path>" holds <count> receivers, and a set of the responses of a head holds two, the left ear and then the right one.`
- A rate outside 8000 to 384000 hertz, which the plugin does not resample: `The responses of the file "<path>" cannot be resampled to the <rate> hertz of the audio. Save the file at that rate.`
- A delay out of range: `A delay of the responses of the file "<path>" is no number of samples between 0 and 65535. Save the file with the delays inside its responses.`
- A set too large for the memory of a device: `The file "<path>" holds <count> directions with <length> samples for each ear at the rate of the audio, more than a set of head responses can hold. Save it with fewer directions or shorter responses.`
- A file too large: `The file "<path>" holds <size> bytes, more than the 67108864 bytes of the largest set of head responses that the plugin reads.`
- A file that changed while it was read: `The file "<path>" ended before its size while it was read. Check that nothing changes it while the app runs.`

## What each platform answers

Every platform reads the same files into the same responses, since the engine part runs everywhere. Only a stereo output plays binaural, as the audio guide of Haylen explains, so the voices of a surround layout pan to its speakers whatever set they use.

## Sample

The app in `sample/` references the plugin with `"path": ".."`, loads the head of `content/heads/sphere.sofa`, shows what the set holds and plays a tone that circles the head through the set of the file or through the head that the engine generates:

```sh
haylen app run sample
haylen app run sample --target ios-simulator
haylen app run sample --target android
haylen app run sample --target web
```

The file `sphere.sofa` is a head of 36 directions that `sample/tools/make-head.py` writes with netCDF4, a sphere whose far ear hears each sound later and duller. Run it from the folder of the sample:

```sh
uv run --no-project --with netCDF4 --with numpy python tools/make-head.py
```

## Tests

The CMake project of `tests/` holds the tests of the engine part, which run it through its entry `haylen_plugin_audio_sofa` with the fakes of the services of the plugin contract from the test kit `haylen::test` of the SDK. They load the files of `tests/data/`, a head of four directions, the same file cut in the middle, a file of another convention and one of three receivers, and check the responses that reach the mixer and the sentence of each file that fails. The command `plugin test` builds them against the desktop SDK of this machine and runs them:

```sh
haylen plugin test path/to/audio-sofa
```

The files come from `tests/tools/make-files.py`, which runs from the folder `tests`:

```sh
uv run --no-project --with netCDF4 --with numpy python tools/make-files.py
```

## Native API

The plugin has no methods of the bridge. Its engine part speaks to the engine through the services of the plugin contract alone.

## License

MIT, like Haylen. libmysofa comes under the BSD 3-Clause License and zlib under the zlib License, which the archives of their releases carry. The texts are in `licenses/`, with those of the search tree and of the resampler that libmysofa holds, and every app of the plugin carries them in its folder `licenses/`, where `system.licensesAsync` of Haylen lists them.
