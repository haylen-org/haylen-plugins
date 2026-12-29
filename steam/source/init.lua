-- Lua API of the Steam plugin, which an app loads with `require('steam')`. It reaches Steamworks on Windows, macOS and Linux: the state of Steam and its user, achievements, stats and leaderboards, the files of Steam Cloud, the overlay with its pages and the store, rich presence, downloadable content, the items of the Workshop that the app mounts over its package, and Steam Input as the source of the actions of the app. Its matches run through `haylen.net` with the transport `steam.Network`, the matchmaker `steam.Lobbies` and the authenticator `steam.Account`.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('steam')
local steam = {}

local Module = {}

Module.kCallOptions = {owner = true, cancel = true, timeout = true}
Module.kListenOptions = {owner = true}
Module.kEvents = {overlayChanged = true, lobbyJoinRequested = true, richPresenceJoinRequested = true, workshopItemInstalled = true, keyboardDismissed = true, shutdown = true}
Module.kDialogs = {friends = true, community = true, players = true, settings = true, officialgamegroup = true, stats = true, achievements = true}
Module.kStatKinds = {integer = true, float = true}
Module.kSorts = {ascending = true, descending = true}
Module.kDisplays = {numeric = true, seconds = true, milliseconds = true}
Module.kRanges = {global = true, aroundUser = true, friends = true}
Module.kCarts = {none = true, add = true, addAndShow = true}
Module.kPositions = {topLeft = true, topRight = true, bottomLeft = true, bottomRight = true}
Module.kWorkshopSorts = {votes = true, recent = true, trend = true, subscriptions = true}
Module.kVisibilities = {public = true, friends = true, private = true, unlisted = true}

-- Checks the options of a function, which take the keys that `known` names and the keys of every call.
function Module.options(options, name, known)
    if options == nil then
        return {}
    end
    if type(options) ~= 'table' then
        error(string.format('The options of "%s" are a table, not a %s.', name, type(options)), 3)
    end
    for key in pairs(options) do
        if not Module.kCallOptions[key] and not (known and known[key]) then
            error('Unknown option "' .. tostring(key) .. '".', 3)
        end
    end
    return options
end

-- Checks that a value is a text that is not empty, which a name or an id of Steam is.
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

-- The names of the services of the plugin that `haylen.net` takes, such as `net.newPeer(steam.transport, 'member', {lobby = id})`.
steam.transport = 'steam.Network'
steam.matchmaker = 'steam.Lobbies'
steam.authenticator = 'steam.Account'

-- Answers `{available = false, reason}` when Steam did not start, such as for an app that Steam did not install, so the app hides what needs Steam.
function steam.statusAsync(options)
    options = Module.options(options, 'statusAsync')
    return Module.call('status', {}, options)
end

function steam.achievementsAsync(options)
    options = Module.options(options, 'achievementsAsync')
    return Module.call('achievements', {}, options)
end

function steam.unlockAchievementAsync(name, options)
    options = Module.options(options, 'unlockAchievementAsync')
    return Module.call('unlockAchievement', {name = Module.text(name, 'unlockAchievementAsync', 'name')}, options)
end

function steam.clearAchievementAsync(name, options)
    options = Module.options(options, 'clearAchievementAsync')
    return Module.call('clearAchievement', {name = Module.text(name, 'clearAchievementAsync', 'name')}, options)
end

function steam.achievementProgressAsync(name, current, max, options)
    options = Module.options(options, 'achievementProgressAsync')
    if math.type(current) ~= 'integer' or math.type(max) ~= 'integer' or current < 0 or max <= current then
        error('The progress of "achievementProgressAsync" is two whole numbers, the current one below the maximum.', 2)
    end
    return Module.call('achievementProgress', {name = Module.text(name, 'achievementProgressAsync', 'name'), current = current, max = max}, options)
end

function steam.statAsync(name, options)
    options = Module.options(options, 'statAsync', {kind = true})
    local kind = Module.choice(options.kind, Module.kStatKinds, 'statAsync', 'kind') or 'integer'
    return Module.call('stat', {name = Module.text(name, 'statAsync', 'name'), kind = kind}, options)
end

function steam.setStatAsync(name, value, options)
    options = Module.options(options, 'setStatAsync', {kind = true, store = true})
    local kind = Module.choice(options.kind, Module.kStatKinds, 'setStatAsync', 'kind') or 'integer'
    if type(value) ~= 'number' or (kind == 'integer' and math.type(value) ~= 'integer') then
        error(string.format('The value of the %s stat of "setStatAsync" is a %s.', kind, kind == 'integer' and 'whole number' or 'number'), 2)
    end
    return Module.call('setStat', {name = Module.text(name, 'setStatAsync', 'name'), value = value, kind = kind, store = options.store ~= false}, options)
end

function steam.storeStatsAsync(options)
    options = Module.options(options, 'storeStatsAsync')
    return Module.call('storeStats', {}, options)
end

function steam.resetStatsAsync(options)
    options = Module.options(options, 'resetStatsAsync', {achievements = true})
    return Module.call('resetStats', {achievements = options.achievements == true}, options)
end

function steam.findLeaderboardAsync(name, options)
    options = Module.options(options, 'findLeaderboardAsync', {create = true, sort = true, display = true})
    local payload = {
        name = Module.text(name, 'findLeaderboardAsync', 'name'),
        create = options.create == true,
        sort = Module.choice(options.sort, Module.kSorts, 'findLeaderboardAsync', 'sort') or 'descending',
        display = Module.choice(options.display, Module.kDisplays, 'findLeaderboardAsync', 'display') or 'numeric',
    }
    return Module.call('findLeaderboard', payload, options)
end

function steam.uploadScoreAsync(board, score, options)
    options = Module.options(options, 'uploadScoreAsync', {force = true, details = true})
    if math.type(score) ~= 'integer' then
        error('The score of "uploadScoreAsync" is a whole number.', 2)
    end
    local payload = {board = Module.text(board, 'uploadScoreAsync', 'board'), score = score, force = options.force == true, details = options.details or {}}
    return Module.call('uploadScore', payload, options)
end

function steam.leaderboardEntriesAsync(board, options)
    options = Module.options(options, 'leaderboardEntriesAsync', {range = true, from = true, to = true})
    local payload = {
        board = Module.text(board, 'leaderboardEntriesAsync', 'board'),
        range = Module.choice(options.range, Module.kRanges, 'leaderboardEntriesAsync', 'range') or 'global',
        from = options.from or 1,
        to = options.to or 10,
    }
    return Module.call('leaderboardEntries', payload, options)
end

function steam.cloudWriteAsync(name, data, options)
    options = Module.options(options, 'cloudWriteAsync')
    if type(data) ~= 'string' then
        error(string.format('The data of "cloudWriteAsync" is a string of bytes, not a %s.', type(data)), 2)
    end
    return Module.call('cloudWrite', {name = Module.text(name, 'cloudWriteAsync', 'name'), bytes = bridge.bytes(data)}, options)
end

function steam.cloudReadAsync(name, options)
    options = Module.options(options, 'cloudReadAsync')
    return Module.call('cloudRead', {name = Module.text(name, 'cloudReadAsync', 'name')}, options)
end

function steam.cloudDeleteAsync(name, options)
    options = Module.options(options, 'cloudDeleteAsync')
    return Module.call('cloudDelete', {name = Module.text(name, 'cloudDeleteAsync', 'name')}, options)
end

function steam.cloudFilesAsync(options)
    options = Module.options(options, 'cloudFilesAsync')
    return Module.call('cloudFiles', {}, options)
end

function steam.openOverlayAsync(dialog, options)
    options = Module.options(options, 'openOverlayAsync')
    return Module.call('openOverlay', {dialog = Module.choice(dialog, Module.kDialogs, 'openOverlayAsync', 'dialog') or 'friends'}, options)
end

function steam.openOverlayPageAsync(url, options)
    options = Module.options(options, 'openOverlayPageAsync', {modal = true})
    return Module.call('openOverlayPage', {url = Module.text(url, 'openOverlayPageAsync', 'address'), modal = options.modal == true}, options)
end

function steam.openStoreAsync(options)
    options = Module.options(options, 'openStoreAsync', {appId = true, cart = true})
    local payload = {cart = Module.choice(options.cart, Module.kCarts, 'openStoreAsync', 'cart') or 'none'}
    payload.appId = options.appId
    return Module.call('openStore', payload, options)
end

function steam.inviteToLobbyAsync(lobby, options)
    options = Module.options(options, 'inviteToLobbyAsync')
    return Module.call('inviteToLobby', {lobby = Module.text(lobby, 'inviteToLobbyAsync', 'lobby')}, options)
end

function steam.setRichPresenceAsync(key, value, options)
    options = Module.options(options, 'setRichPresenceAsync')
    if type(value) ~= 'string' then
        error(string.format('The value of "setRichPresenceAsync" is a text, not a %s.', type(value)), 2)
    end
    return Module.call('setRichPresence', {key = Module.text(key, 'setRichPresenceAsync', 'key'), value = value}, options)
end

function steam.clearRichPresenceAsync(options)
    options = Module.options(options, 'clearRichPresenceAsync')
    return Module.call('clearRichPresence', {}, options)
end

function steam.ownsAppAsync(appId, options)
    options = Module.options(options, 'ownsAppAsync')
    if math.type(appId) ~= 'integer' then
        error('The app of "ownsAppAsync" is the whole number of its Steam app id.', 2)
    end
    return Module.call('ownsApp', {appId = appId}, options)
end

function steam.dlcAsync(options)
    options = Module.options(options, 'dlcAsync')
    return Module.call('dlc', {}, options)
end

function steam.installDlcAsync(appId, options)
    options = Module.options(options, 'installDlcAsync')
    return Module.call('installDlc', {appId = appId}, options)
end

function steam.uninstallDlcAsync(appId, options)
    options = Module.options(options, 'uninstallDlcAsync')
    return Module.call('uninstallDlc', {appId = appId}, options)
end

function steam.setNotificationPositionAsync(position, options)
    options = Module.options(options, 'setNotificationPositionAsync')
    return Module.call('setNotificationPosition', {position = Module.choice(position, Module.kPositions, 'setNotificationPositionAsync', 'position') or 'bottomRight'}, options)
end

function steam.setFloatingKeyboardAsync(enabled, options)
    options = Module.options(options, 'setFloatingKeyboardAsync')
    return Module.call('setFloatingKeyboard', {enabled = enabled ~= false}, options)
end

function steam.workshopItemsAsync(options)
    options = Module.options(options, 'workshopItemsAsync')
    return Module.call('workshopItems', {}, options)
end

function steam.queryWorkshopAsync(options)
    options = Module.options(options, 'queryWorkshopAsync', {sort = true, page = true, text = true})
    local payload = {sort = Module.choice(options.sort, Module.kWorkshopSorts, 'queryWorkshopAsync', 'sort') or 'votes', page = options.page or 1}
    payload.text = options.text
    return Module.call('queryWorkshop', payload, options)
end

function steam.subscribeAsync(id, options)
    options = Module.options(options, 'subscribeAsync')
    return Module.call('subscribe', {id = Module.text(id, 'subscribeAsync', 'item')}, options)
end

function steam.unsubscribeAsync(id, options)
    options = Module.options(options, 'unsubscribeAsync')
    return Module.call('unsubscribe', {id = Module.text(id, 'unsubscribeAsync', 'item')}, options)
end

function steam.downloadItemAsync(id, options)
    options = Module.options(options, 'downloadItemAsync', {highPriority = true})
    return Module.call('downloadItem', {id = Module.text(id, 'downloadItemAsync', 'item'), highPriority = options.highPriority ~= false}, options)
end

function steam.mountWorkshopItemAsync(id, options)
    options = Module.options(options, 'mountWorkshopItemAsync')
    return Module.call('mountWorkshopItem', {id = Module.text(id, 'mountWorkshopItemAsync', 'item')}, options)
end

function steam.unmountWorkshopItemAsync(id, options)
    options = Module.options(options, 'unmountWorkshopItemAsync')
    return Module.call('unmountWorkshopItem', {id = Module.text(id, 'unmountWorkshopItemAsync', 'item')}, options)
end

function steam.createItemAsync(options)
    options = Module.options(options, 'createItemAsync')
    return Module.call('createItem', {}, options)
end

function steam.submitItemAsync(id, options)
    options = Module.options(options, 'submitItemAsync', {title = true, description = true, folder = true, preview = true, visibility = true, note = true})
    local payload = {id = Module.text(id, 'submitItemAsync', 'item')}
    payload.title = options.title
    payload.description = options.description
    payload.folder = options.folder
    payload.preview = options.preview
    payload.visibility = Module.choice(options.visibility, Module.kVisibilities, 'submitItemAsync', 'visibility')
    payload.note = options.note
    return Module.call('submitItem', payload, options)
end

function steam.bindActionAsync(action, options)
    options = Module.options(options, 'bindActionAsync', {steamAction = true, analog = true})
    local payload = {action = Module.text(action, 'bindActionAsync', 'action'), analog = options.analog == true}
    payload.steamAction = options.steamAction
    return Module.call('bindAction', payload, options)
end

function steam.unbindActionAsync(action, options)
    options = Module.options(options, 'unbindActionAsync')
    return Module.call('unbindAction', {action = Module.text(action, 'unbindActionAsync', 'action')}, options)
end

function steam.activateActionSetAsync(set, options)
    options = Module.options(options, 'activateActionSetAsync')
    return Module.call('activateActionSet', {set = Module.text(set, 'activateActionSetAsync', 'action set')}, options)
end

function steam.showBindingPanelAsync(options)
    options = Module.options(options, 'showBindingPanelAsync')
    return Module.call('showBindingPanel', {}, options)
end

function steam.actionOriginsAsync(steamAction, options)
    options = Module.options(options, 'actionOriginsAsync', {set = true, analog = true})
    local payload = {steamAction = Module.text(steamAction, 'actionOriginsAsync', 'action'), analog = options.analog == true}
    payload.set = options.set
    return Module.call('actionOrigins', payload, options)
end

-- Listens to an event of Steam with its table, and the connection ends with the owner.
function steam.on(event, listener, options)
    if not Module.kEvents[event] then
        error(string.format('The plugin "steam" has no event "%s". Its events are "overlayChanged", "lobbyJoinRequested", "richPresenceJoinRequested", "workshopItemInstalled", "keyboardDismissed" and "shutdown".', tostring(event)), 2)
    end
    for key in pairs(options or {}) do
        if not Module.kListenOptions[key] then
            error('Unknown option "' .. tostring(key) .. '".', 2)
        end
    end
    options = options or {}
    return handle:on(event, listener, {owner = options.owner})
end

return steam
