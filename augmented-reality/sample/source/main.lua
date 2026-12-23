-- The sample of the Augmented Reality plugin: a page that says whether the device runs augmented reality, a session that shows the room, with a ring where the middle of the screen meets a surface and blocks that the person places there, and a session that follows the body or the face of a person.
local scene = require('haylen.scene')

local Home = require('home')

scene.push(Home())
