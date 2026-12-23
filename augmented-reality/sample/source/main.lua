-- The sample of the Augmented Reality plugin: a page that says whether the device runs augmented reality, and a session that shows the room, a ring where the middle of the screen meets a surface, blocks that the person places there and what the session knows of the room.
local scene = require('haylen.scene')

local Home = require('home')

scene.push(Home())
