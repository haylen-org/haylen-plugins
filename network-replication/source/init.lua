-- Lua API of the Network Replication plugin, which an app loads with `require('network-replication')`. It runs the network model of replicated state on the pieces of the engine: the state replicator and the clock of a match of `haylen.net`, and any peer of `haylen.net`. One player decides the state of the match, such as a dedicated server or the player who hosts it, and every other player shows it.
local Session = require('network-replication.session')

local networkReplication = {}

-- Makes a replication session for the peer of a match, as the README describes with every option.
function networkReplication.newSession(options)
    return Session.new(options)
end

return networkReplication
