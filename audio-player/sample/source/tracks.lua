-- The tracks of the sample, which the queue plays and the library lists, with the logo of the sample as their artwork.
local assets = require('haylen.assets')

local Tracks = {}

Tracks.artwork = assets.bytes('logo.png')

function Tracks.new(id, title)
    return {id = id, title = title, artist = 'The island band', album = 'Tides', sound = 'audio/harbor-loop.ogg', artwork = Tracks.artwork}
end

-- The two tracks that the queue starts with.
function Tracks.album()
    return {Tracks.new('dawn', 'Harbor at dawn'), Tracks.new('dusk', 'Harbor at dusk')}
end

return Tracks
