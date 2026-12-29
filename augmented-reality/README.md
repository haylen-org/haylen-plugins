# 📱 Augmented Reality

The Augmented Reality plugin for [Haylen](https://github.com/haylen-org/haylen) apps shows what the app draws in the room of the person, through the camera of a phone or a tablet. It adds a runtime to `haylen.xr` for sessions of the mode `immersiveAr`, over ARKit on iPhones and iPads and over ARCore on Android, so an app opens and draws the same session on both through [`haylen.xr`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/xr.md), as in a browser with augmented reality. The [guide of augmented reality](https://github.com/haylen-org/haylen/blob/main/docs/xr/augmented-reality.md) of the engine explains how an app draws the camera, the light and the depth of a session. The camera belongs to the [Camera plugin](../device-camera), which owns its permission.

| Platform | Native part | Runtime |
| --- | --- | --- |
| iPhone and iPad | The engine part of `engine/`, C++ and Objective-C++ | `arKit`, over the world, the body and the face tracking of ARKit. |
| Android | The engine part of `engine/`, C++, and the library module in `android/`, Kotlin | `arCore`, over ARCore, on the devices that Google certified for it. |

## Installation

The plugin depends on the [`device-camera`](../device-camera) plugin, which depends on the [`system-permissions`](../system-permissions) plugin, so the app lists the three:

```sh
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path system-permissions --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path device-camera --reference --app my-app
haylen plugin add https://github.com/haylen-org/haylen-plugins --ref main --path augmented-reality --reference --app my-app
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
        "device-camera": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "device-camera",
            "parameters": {
                "cameraUsage": "The app shows your room and places its models in it."
            }
        },
        "augmented-reality": {
            "git": "https://github.com/haylen-org/haylen-plugins",
            "ref": "main",
            "path": "augmented-reality"
        }
    }
}
```

Without `--reference`, the commands copy the plugins into `plugins/` of the app instead. The plugin has no parameters. To stay on one version of the plugins, the app names a commit in `ref` instead of the branch `main`.

## Setup

- **iOS and iPadOS.** The prompt of the camera shows the text of the parameter `cameraUsage` of the Device Camera plugin. The engine part links `ARKit.framework`, `AVFoundation.framework`, `CoreGraphics.framework` and `CoreVideo.framework`. The simulator runs no ARKit, so it answers `unsupported`.
- **Android.** The module depends on ARCore of Google, `com.google.ar:core`, whose library the engine part links. Its manifest marks ARCore as optional, so the app installs on every device and asks `xr.sessionSupportAsync` whether this one runs augmented reality. ARCore itself runs in the app Google Play Services for AR, which a session asks the person to install or update from the Play Store where the device lacks it. The first question about a device may ask Google over the network. The build of the engine part downloads the archive of ARCore and its C header once and checks each by its SHA-256.

## A session

The app opens the session with [`xr.requestSessionAsync`](https://github.com/haylen-org/haylen/blob/main/docs/lua-api/xr.md#xrrequestsessionasyncoptions). The runtime asks for the camera first where the app does not hold it yet, then, on Android, for the install of Google Play Services for AR, and rejects with the code `denied` when the person refuses either one.

```lua
local ar = require('augmented-reality')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local nodes = require('haylen.nodes')
local scene = require('haylen.scene')
local xr = require('haylen.xr')

local Scene = {}

function Scene:enter()
    self.world = graphics3d.renderWorld(nodes.newWorld({owner = self}))
    self.camera = graphics3d.newCamera({exposure = ar.exposure, post = {toneMapping = 'none'}})
    haylen.spawn(function()
        local session, message = xr.requestSessionAsync({
            mode = 'immersiveAr',
            space = 'localFloor',
            required = {'hitTest'},
            optional = {'planeDetection', 'lightEstimation', 'depthSensing'},
            owner = self,
        }):await()
        self.session = session
        if not session then
            print(message)
        end
    end, {owner = self})
end

function Scene:render()
    if self.session and self.session.shown then
        graphics3d.renderSession(self.world, self.session, self.camera)
    end
end

scene.push(Scene)
```

A session has one view, which fills the window of the app and turns with the screen. It runs in the state `focused` from the first image of the camera on. While the app is in the background the session gives the camera back and shows no frame, and it goes on by itself once the app is active again. A session that the system ends, such as one whose camera broke, takes the state `lost` and then `ended`, and the log says why.

### Spaces

| Space | Where it is |
| --- | --- |
| `local` | Where the device was when the session found its place in the room, upright and turned the way the device looked. |
| `localFloor` and `unbounded` | The same place on the floor. The floor starts 1.4 meters under the device and moves to the lowest level surface once the session finds it, at least 0.4 meters under the start. |

An app that runs inside another app has no window of its own, so `xr.sessionSupportAsync` answers `unsupported` there with the reason, and `xr.requestSessionAsync` fails with the code `unsupported`.

A session refuses the spaces `stage` and `viewer` with the code `unsupported`, since a room has no bounds that the person set up and the views of a phone move with it. A hit test and `session:locate` take the space `viewer`, which is the device.

### Features

An app names the features that it needs in `required` and the ones that it uses where the device has them in `optional`, and `session.features` lists the ones that the session has. A feature that the device lacks refuses a session that requires it, with the reason.

| Feature | What it gives | iOS and iPadOS | Android |
| --- | --- | --- | --- |
| `cameraAccess` | The images in `session.cameras`. | Every device. | Every device. |
| `hitTest` | `session:addHitTest`. | Every device. | Every device. |
| `anchors` | `session:addAnchor`. | Every device. | Every device. |
| `planeDetection` | `session.planes`. | Every device. The label is `wall`, `floor`, `ceiling`, `table`, `seat`, `window`, `door` or `''`. | Every device. The label is `''`, since ARCore tells no kind of a plane. |
| `meshDetection` | `session.sceneMeshes`. | Devices with a LiDAR scanner. | Never, since ARCore builds no meshes of the room. |
| `lightEstimation` | `session.light`. | The illuminance and the color of the light from every side. ARKit estimates no harmonics and no strongest light. | The harmonics and the strongest light with its direction. |
| `depthSensing` | `session.depths` and `session:depthAt`. | Devices with a LiDAR scanner. | The devices that ARCore measures depth on, most from the motion of the camera. |
| `bodyTracking` | `session.body`. | Devices with an A12 processor or a later one. | Never, since ARCore follows no body. |
| `faceTracking` | `session.face`. | Devices with the Apple Neural Engine. | Never, since ARCore gives the pose and the mesh of a face and no expressions. |

The runtime shows the images of the camera and finds planes for the floor and the hit tests in every session, whatever its features, and the feature `planeDetection` alone puts the planes into `session.planes`.

The images stay on the GPU, so the camera costs no copy of its pixels on the processor. On Android this needs a driver that samples the video of a camera, through Vulkan with its conversions of YCbCr or through OpenGL ES with its external textures. On a device whose driver lacks them, the plugin converts the image that ARCore gives the processor in each frame.

### The body and the face of a person

On iOS and iPadOS, a session with the feature `bodyTracking` follows the body of one person before the back camera and one with `faceTracking` follows a face. The app reads them in `session.body` and `session.face`, or moves an avatar with the skeleton modifiers `trackedBody` and `trackedFace`, as the [guide of the input of XR](https://github.com/haylen-org/haylen/blob/main/docs/xr/input.md#the-body-and-the-face) explains.

```lua
local async = require('async')
local events = require('haylen.events')
local xr = require('haylen.xr')

events.on('xrFaceChanged', function(event)
    print(event.tracked and 'The camera sees a face.' or 'The face left.')
end)

async.spawn(function()
    local session, message = xr.requestSessionAsync({mode = 'immersiveAr', required = {'faceTracking'}, optional = {'lightEstimation'}}):await()
    if not session then
        print(message)
    end
end)
```

ARKit runs one kind of session at a time, so the features that the app asks for decide what the camera shows and what else the session has:

| The app asks for | The camera | What the session lacks |
| --- | --- | --- |
| `bodyTracking` | The back camera, with planes, hit tests and anchors. | `faceTracking` and `meshDetection`, and `depthSensing` on a device that does not measure it along with a body. |
| `faceTracking` without `hitTest`, `planeDetection`, `meshDetection` and `depthSensing` | The front camera, which shows the person as other people see them and not as a mirror. | The features of the room that the app left out. |
| `faceTracking` with one of these four features | The back camera, while the front camera reads the face of the person who holds the device. | Nothing. A device that runs only one of its cameras at a time refuses the feature. |

Of two features that ARKit does not run together, the session keeps the one that the app names in `required`. It keeps `bodyTracking` where both are in `optional`, and it refuses an app that requires both.

- **Body.** ARKit follows one person and gives every joint the same trust, so `confidence` is `1`. The joints `spine`, `chest` and `upperChest` are the first, the fourth and the seventh joint of the spine of ARKit.
- **Face.** ARKit gives the 52 expressions with the head, and both confidences are `1`. A session with the front camera finds no floor, so the space `localFloor` stays 1.4 meters under the device.
- **The App Store.** Apple requires a privacy policy that tells people how an app uses the data of their face. The engine part of the plugin names the face tracking of ARKit in every app, so the review may ask about it in an app that does not use it.

### Hit tests

The kinds that a hit test asks for meet these parts of the room:

| Kind | iOS and iPadOS | Android |
| --- | --- | --- |
| `plane` | The planes that ARKit found, within their outline. | The planes that ARCore found, within their outline. |
| `depth` | The surfaces that ARKit estimates, measured by the scanner where the device has one. | The depth that ARCore measured, in a session with the feature `depthSensing`. |
| `point` | None, since ARKit offers no hit tests of its feature points. | The feature points of ARCore that have a normal. |
| `mesh` | None. ARKit meets the surfaces of its meshes as `depth`. | None. |

A session holds at most 64 hit tests at once.

### Light

ARKit and ARCore tell the light in relation to the image of the camera, so the plugin turns it into lux for a camera of the app with the exposure [`ar.exposure`](#arexposure), which shows a white surface under 500 lux as white. A room that the camera of the device exposes well therefore reads about 500 lux, whatever a light meter in the room says.

### Native objects

A plugin that adds what this one does not offer, such as images that ARKit finds, reaches the objects of the system through `getNative` of the session of the plugin contract. An object belongs to the session and is valid on the frame thread while the session runs.

| Name | iOS and iPadOS | Android |
| --- | --- | --- |
| `session` | The `ARSession`. | The `ArSession`. |
| `frame` | 0. | The `ArFrame` of the newest update. |

## Lua API

```lua
local ar = require('augmented-reality')
```

### ar.exposure

The exposure, `math.pi / 500`, of a camera of `graphics3d.newCamera` that shows a white surface of the app as bright as the camera of the device shows a white surface of the room.

### ar.permissionAsync()

The function [`deviceCamera.permissionAsync`](../device-camera/README.md#devicecamerapermissionasync) of the Device Camera plugin, which tells the state of the permission `camera` without asking the person.

### ar.requestPermissionAsync()

The function [`deviceCamera.requestPermissionAsync`](../device-camera/README.md#devicecamerarequestpermissionasync) of the Device Camera plugin, which asks the person for the camera, such as after the app explained why. A session asks by itself where the app does not hold the permission yet.

```lua
local ar = require('augmented-reality')
local async = require('async')
local xr = require('haylen.xr')

async.spawn(function()
    local support = xr.sessionSupportAsync('immersiveAr'):await()
    if support.state == 'unsupported' then
        print(support.message)
        return
    end

    local state = ar.permissionAsync():await()
    print('Augmented reality is ' .. support.state .. ' and the camera ' .. tostring(state) .. '.')
end)
```

## What each platform answers

| Answer | iOS and iPadOS | Android |
| --- | --- | --- |
| `granted` | The device runs ARKit and the app holds the camera. | The device runs ARCore, Google Play Services for AR is installed and the app holds the camera. |
| `prompt` | The person was not asked for the camera yet. | The person was not asked for the camera yet, or Google Play Services for AR is missing or too old. |
| `denied` | The person or the settings of the device keep the camera from the app. | The person keeps the camera from the app. |
| `unsupported` | The simulator, or a device without ARKit. | A device that Google did not certify for ARCore, or one whose first check could not reach Google. |

## Platforms without the plugin

On Mac Catalyst, tvOS, visionOS, macOS, the web, Windows and Linux the plugin adds no runtime, so its Lua module loads there and the engine answers the sessions with its own runtimes. A browser runs augmented reality through the runtime `webXr` of the engine, and Apple Vision Pro shows the world around the person through its own runtime. Macs, Apple TV, Windows and Linux offer no augmented reality to apps, so `xr.sessionSupportAsync` answers `unsupported` there.

## Sample

The app in `sample/` references the plugin with `"path": ".."`. It says whether the device runs augmented reality, opens the room, places blocks where a ring lies on a surface and lists what the session knows of the room. On iOS and iPadOS it also puts a hat on a person, with a block on each joint of a body or the strongest expressions of a face:

```sh
haylen app run sample --target ios --device <identifier>
haylen app run sample --target android --device <identifier>
```

## Tests

The tests in `tests/` run the engine part against a tracker of their own and the fakes of the test kit of the engine, with no device: the spaces, the hit tests, the light, the images of the camera, the body and the face of a person and every way a session ends. The command builds and runs them:

```sh
haylen plugin test augmented-reality
```

The UI tests in `sample/ui-tests` open the room, check that its session gives the hit tests, keep a picture of it and end the session. They run on a physical device, since the simulator and the emulator give the app no augmented reality to check:

```sh
haylen app test sample --target ios --device <name or UDID>
haylen app test sample --target android --device <identifier>
```
