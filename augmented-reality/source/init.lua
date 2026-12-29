-- Lua API of the Augmented Reality plugin, which an app loads with `require('augmented-reality')`. The sessions themselves are those of `haylen.xr`, whose mode `immersiveAr` the engine part of the plugin runs on iOS, iPadOS and Android, so this module holds only what an app of such a session needs besides them.
local deviceCamera = require('device-camera')

local ar = {}

-- The exposure of a camera of 3D that shows a white surface of the app under 500 lux as white as the camera of the device shows the room, for `graphics3d.newCamera`.
ar.exposure = math.pi / 500

-- The state of the permission `camera` that a session needs, and the request of the person for it, both answered by the plugin `device-camera`, which owns it.
ar.permissionAsync = deviceCamera.permissionAsync
ar.requestPermissionAsync = deviceCamera.requestPermissionAsync

return ar
