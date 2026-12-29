-- Lua API of the plugin of Epic Online Services, which an app loads with `require('epic-online-services')`. It reaches the services of Epic on Windows, macOS, Linux, iOS and Android: the sign-in of the user with an Epic account, an account of the device or the account of another platform, achievements, stats and leaderboards, and the overlay with the friends of the user. Its matches run through `haylen.net` with the transport `epic-online-services.Network`, the matchmaker `epic-online-services.Lobbies` and the authenticator `epic-online-services.Account`.
local bridge = require('haylen.bridge')
local net = require('haylen.net')

local handle = bridge.plugin('epic-online-services')
local epicOnlineServices = {}

local Module = {}

Module.kCallOptions = {owner = true, cancel = true, timeout = true}
Module.kListenOptions = {owner = true}
Module.kEvents = {overlayChanged = true, lobbyJoinRequested = true, achievementUnlocked = true, signInExpiring = true, signedOut = true}
Module.kMethods = {accountPortal = true, persistent = true, exchangeCode = true, developer = true, deviceId = true, external = true}
Module.kTypes = {steamSessionTicket = true, appleIdToken = true, googleIdToken = true, openIdAccessToken = true, discordAccessToken = true, itchioJwt = true}
Module.kSignInOptions = {method = true, token = true, host = true, credential = true, type = true, displayName = true, owner = true, cancel = true}

-- Checks the options of a function, which take the keys of every call.
function Module.options(options, name)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not Module.kCallOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

-- Checks that a value is a text that is not empty, which a name or an id of the service is.
function Module.text(value, name, what)
    if type(value) ~= 'string' or value == '' then
        error(string.format('The %s of "%s" is a text that is not empty, not a %s.', what, name, type(value)), 3)
    end
    return value
end

-- Checks that a value is one of the names of a table.
function Module.choice(value, known, name, what)
    if value ~= nil and not known[value] then
        error(string.format('The %s of "%s" cannot be "%s".', what, name, tostring(value)), 3)
    end
    return value
end

-- Calls a method of the engine part with the options of every call.
function Module.call(method, payload, options)
    return handle:callAsync(method, payload, {owner = options.owner, cancel = options.cancel, timeout = options.timeout})
end

-- The names of the services of the plugin that `haylen.net` takes, such as `net.newPeer(epicOnlineServices.transport, 'member', {lobby = id})`.
epicOnlineServices.transport = 'epic-online-services.Network'
epicOnlineServices.matchmaker = 'epic-online-services.Lobbies'
epicOnlineServices.authenticator = 'epic-online-services.Account'

-- Whether the platform runs the engine part of the plugin, which Windows, macOS, Linux, iOS and Android do.
function epicOnlineServices.supported()
    return handle.native
end

-- Answers whether the SDK started, why it did not and who signed in, so the app hides what needs the service.
function epicOnlineServices.statusAsync(options)
    options = Module.options(options, 'statusAsync')
    return Module.call('status', {}, options)
end

-- Signs the user in through `net.signInAsync` with the authenticator of the plugin, by the method that `options.method` names, `accountPortal` when it names none.
function epicOnlineServices.signInAsync(options)
    options = options or {}
    if type(options) ~= 'table' then
        error(string.format('The options of "signInAsync" are a table, not a %s.', type(options)), 2)
    end
    for key in pairs(options) do
        if not Module.kSignInOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    local method = Module.choice(options.method, Module.kMethods, 'signInAsync', 'method') or 'accountPortal'
    local parameters = {method = method, token = options.token, host = options.host, credential = options.credential, type = options.type, displayName = options.displayName}
    if method == 'external' then
        Module.choice(Module.text(options.type, 'signInAsync', 'type'), Module.kTypes, 'signInAsync', 'type')
    end
    return net.signInAsync(epicOnlineServices.authenticator, {parameters = parameters, owner = options.owner, cancel = options.cancel})
end

-- Ends the sign-in of the user with the service.
function epicOnlineServices.signOut()
    net.signOut(epicOnlineServices.authenticator)
end

-- Forgets the login of the Epic account that the SDK kept, so the next sign-in with `persistent` fails and the app shows the account portal again.
function epicOnlineServices.forgetSignInAsync(options)
    options = Module.options(options, 'forgetSignInAsync')
    return Module.call('forgetSignIn', {}, options)
end

-- Answers every achievement of the product with the progress of the user.
function epicOnlineServices.achievementsAsync(options)
    options = Module.options(options, 'achievementsAsync')
    return Module.call('achievements', {}, options)
end

-- Unlocks an achievement of the user by the id that the Developer Portal of Epic gives it.
function epicOnlineServices.unlockAchievementAsync(id, options)
    options = Module.options(options, 'unlockAchievementAsync')
    return Module.call('unlockAchievement', {id = Module.text(id, 'unlockAchievementAsync', 'id')}, options)
end

-- Adds an amount to a stat of the user, which the service aggregates as the Developer Portal of Epic defines it.
function epicOnlineServices.ingestStatAsync(name, amount, options)
    options = Module.options(options, 'ingestStatAsync')
    if math.type(amount) ~= 'integer' then
        error(string.format('The amount of "ingestStatAsync" is an integer, not a %s.', math.type(amount) or type(amount)), 2)
    end
    return Module.call('ingestStat', {name = Module.text(name, 'ingestStatAsync', 'name'), amount = amount}, options)
end

-- Answers the values of the stats of the user that `names` lists, as a table of each name and its value.
function epicOnlineServices.statsAsync(names, options)
    options = Module.options(options, 'statsAsync')
    if type(names) ~= 'table' or #names == 0 then
        error('The names of "statsAsync" are a list of texts that is not empty.', 2)
    end
    for index, name in ipairs(names) do
        Module.text(name, 'statsAsync', 'name ' .. index)
    end
    return Module.call('stats', {names = names}, options)
end

-- Answers the entries of a leaderboard of the product, each with its `rank`, `score`, `user` and `name`.
function epicOnlineServices.leaderboardAsync(id, options)
    options = Module.options(options, 'leaderboardAsync')
    return Module.call('leaderboard', {id = Module.text(id, 'leaderboardAsync', 'id')}, options)
end

-- Opens the friends of the Epic account in the overlay of the service.
function epicOnlineServices.showFriendsAsync(options)
    options = Module.options(options, 'showFriendsAsync')
    return Module.call('showFriends', {}, options)
end

-- Listens to an event of the plugin, such as `lobbyJoinRequested`, and returns its connection.
function epicOnlineServices.on(event, listener, options)
    if not Module.kEvents[event] then
        error(string.format('The plugin "epic-online-services" has no event "%s". Its events are "overlayChanged", "lobbyJoinRequested", "achievementUnlocked", "signInExpiring" and "signedOut".', tostring(event)), 2)
    end
    for key in pairs(options or {}) do
        if not Module.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    options = options or {}
    return handle:on(event, listener, {owner = options.owner})
end

return epicOnlineServices
