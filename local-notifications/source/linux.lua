-- The notifications of Linux. The notification server of the desktop, which owns `org.freedesktop.Notifications` on the session bus, shows a notification at once and keeps none that waits. So this module serves the Lua API of the plugin in Lua: it waits for each notification with the event loop of the app, while the app runs, and hands it to the engine part of `engine/`, which shows it through the server and reports the taps and the closes of the person.
local async = require('async')
local bridge = require('haylen.bridge')
local datetime = require('datetime')
local haylen = require('haylen')
local log = require('haylen.log')
local signal = require('haylen.signal')

local linux = {}

-- The taps that wait for the first listener of `opened`, as a retained event of the bridge waits.
local kMaxRetained = 32

local function now()
    return datetime.now():millis() / 1000
end

local function describe(notification)
    return {id = notification.id, title = notification.title, body = notification.body, date = notification.date, data = notification.data}
end

local function byDate(entries)
    local list = {}
    for _, entry in pairs(entries) do
        list[#list + 1] = describe(entry.notification)
    end
    table.sort(list, function(a, b) return a.date < b.date end)
    return list
end

-- Every function answers like the bridge call of the other platforms, with a promise that resolves on the event loop.
local function answer(value)
    return async.promise(function() return value end)
end

-- Returns the Lua API of the plugin on Linux, whose state belongs to the app that loaded the module, and turns the events of the engine part into the taps of the event `opened`.
function linux.new(handle)
    local api = {}
    local waiting = {}
    local shown = {}
    local idsOfServer = {}
    local opened = signal.newSignal('local-notifications.opened')
    local retained = {}

    -- The engine part reads the texts of a notification from the byte buffers of the call in their order. The identifier of the app names its desktop entry, which the Linux project installs.
    local function show(notification)
        local method = notification.sound and 'show' or 'showSilent'
        local texts = {bridge.bytes(notification.title), bridge.bytes(notification.body), bridge.bytes(haylen.config.name), bridge.bytes(haylen.config.identifier)}
        local result, message = handle:callAsync(method, texts):await()
        if not result then
            log.warning(string.format('The notification "%s" did not show: %s', notification.id, message))
            return
        end
        notification.date = now()
        shown[notification.id] = {notification = notification, serverId = result.serverId}
        idsOfServer[result.serverId] = notification.id
    end

    local function forget(id)
        local entry = waiting[id]
        if entry then
            entry.task.cancel()
            waiting[id] = nil
        end

        local showing = shown[id]
        if showing then
            idsOfServer[showing.serverId] = nil
            shown[id] = nil
            handle:send('close', {showing.serverId})
        end
    end

    -- A tap that comes while nothing listens waits for the first listener, and the oldest one goes first once more than the bound wait.
    local function open(payload)
        if opened.size > 0 then
            opened:emit(payload)
            return
        end
        retained[#retained + 1] = payload
        if #retained > kMaxRetained then
            table.remove(retained, 1)
        end
    end

    function api.schedule(params)
        forget(params.id)
        local date = params.date or now() + params.seconds
        local notification = {id = params.id, title = params.title, body = params.body, date = date, sound = params.sound, data = params.data}
        local task = async.spawn(function()
            async.sleep(math.max(0, date - now()) * 1000):await()
            waiting[notification.id] = nil
            show(notification)
        end)
        waiting[notification.id] = {notification = notification, task = task}
        return answer({id = notification.id, date = date})
    end

    function api.cancel(id)
        forget(id)
        return answer({})
    end

    function api.cancelAll()
        local ids = {}
        for id in pairs(waiting) do
            ids[#ids + 1] = id
        end
        for id in pairs(shown) do
            ids[#ids + 1] = id
        end
        for _, id in ipairs(ids) do
            forget(id)
        end
        return answer({})
    end

    function api.pending()
        return answer(byDate(waiting))
    end

    function api.delivered()
        return answer(byDate(shown))
    end

    -- The first listener receives the taps that waited on the next pass of the event loop, in their order, before any newer tap.
    function api.onOpened(listener, options)
        if options ~= nil and type(options) ~= 'table' then
            error('The options of "localNotifications.on" are a table.', 3)
        end
        for key in pairs(options or {}) do
            if key ~= 'owner' then
                error(string.format('Unknown option "%s".', tostring(key)), 3)
            end
        end

        local connection = opened:connect(listener, options)
        if #retained > 0 then
            async.spawn(function()
                async.yield():await()
                local taps = retained
                retained = {}
                for _, payload in ipairs(taps) do
                    open(payload)
                end
            end)
        end
        return connection
    end

    handle:on('activated', function(event)
        local id = idsOfServer[event.serverId]
        if id then
            open({id = id, data = shown[id].notification.data})
        end
    end)

    handle:on('closed', function(event)
        local id = idsOfServer[event.serverId]
        if id then
            idsOfServer[event.serverId] = nil
            shown[id] = nil
        end
    end)

    return api
end

return linux
