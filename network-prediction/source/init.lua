-- Lua API of the Network Prediction plugin, which an app loads with `require('network-prediction')`. It adds the prediction of the own moves of every player to a match of the Network Replication plugin: the authority runs the commands of the players, and each player runs its own at once and corrects itself with the state that the authority sends.
local Session = require('network-prediction.session')

local networkPrediction = {}

-- Makes a prediction session for the peer of a match, as the README describes with every option.
function networkPrediction.newSession(options)
    return Session.new(options)
end

return networkPrediction
