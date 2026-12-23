-- Lua API of the Network Rollback plugin, which an app loads with `require('network-rollback')`. It runs the network model of rollback on the pieces of the engine: the snapshots of `haylen.snapshots`, the command history and the clock of a match of `haylen.net`, and any peer of `haylen.net`, so a match plays over the local network, a UDP session, WebRTC, the network of a store or the adapter of a game server alike.
local Session = require('network-rollback.session')

local networkRollback = {}

-- Makes a rollback session for the peer of a match, as the README describes with every option.
function networkRollback.newSession(options)
    return Session.new(options)
end

return networkRollback
