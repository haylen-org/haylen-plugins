-- The sample of the Push Notifications plugin: a button for every call of the plugin and for the permission, and a log of every answer, message and tap, also the tap that launched the app. Mouse, touch, keyboard, gamepads and TV remotes drive the buttons through the focus of the UI.
local haylen = require('haylen')
local json = require('json')
local localNotifications = require('local-notifications')
local pushNotifications = require('push-notifications')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Sample = {}
Sample.__index = Sample

local kMaxLines = 40

-- A device without a connection gets its token once it has one, so the call gives up after these seconds.
local kTimeout = 30

function Sample.new()
    return setmetatable({lines = {}}, Sample)
end

-- Writes a line at the end of the log, which keeps its last lines.
function Sample:log(text)
    print(text)
    table.insert(self.lines, text)
    if #self.lines > kMaxLines then
        table.remove(self.lines, 1)
    end
    local labels = {}
    for index, line in ipairs(self.lines) do
        labels[index] = ui.label{text = line, font = 'caption', wrap = true}
    end
    self.gui:replaceChildren('lines', {ui.column{gap = 6, children = labels}})
    self.gui:command('log', 'scrollTo', {offset = 1e9, animated = false})
end

-- Awaits the call that `start` returns and logs its answer or its failure under the name of the action.
function Sample:try(name, start)
    haylen.spawn(function()
        local result, message, failure = start():await()
        if failure then
            self:log(string.format('%s failed with the code "%s": %s', name, tostring(failure.code), message))
            return
        end
        self:log(string.format('%s: %s', name, type(result) == 'string' and result or json.encode(result)))
    end, {owner = self})
end

function Sample:logMessage(name, message)
    self:log(string.format('%s: title "%s", body "%s", data %s, silent %s', name, message.title or '', message.body or '', json.encode(message.data), tostring(message.silent)))
end

function Sample:enter()
    local actions = {
        {'Permission', function() self:try('Permission', localNotifications.permissionAsync) end},
        {'Ask', function() self:try('Ask', localNotifications.requestPermissionAsync) end},
        {'Subscribe', function()
            self:try('Subscribe', function() return pushNotifications.subscribeAsync({timeout = kTimeout}) end)
        end},
        {'Unsubscribe', function() self:try('Unsubscribe', pushNotifications.unsubscribeAsync) end},
    }
    local buttons = {}
    for index, action in ipairs(actions) do
        buttons[index] = ui.button{id = 'action' .. index, text = action[1], onClick = action[2]}
    end

    local available = pushNotifications.supported() and 'The native part runs here.' or ('The plugin has no native part on "' .. haylen.platform .. '", so its calls fail with "unsupported".')
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 32,
        ui.label{text = 'Push notifications on "' .. haylen.platform .. '"', font = 'title'},
        ui.label{text = available, color = 'textMuted', wrap = true},
        ui.row{gap = 16, wrap = true, children = buttons},
        ui.card{grow = 1, ui.scroll{id = 'log', grow = 1, ui.column{id = 'lines'}}},
    }}, {owner = self})

    -- Gamepads and TV remotes move the focus, so the first button starts with it.
    self.gui:command('action1', 'focus')

    pushNotifications.on('subscribed', function(subscription)
        self:log('Subscribed: ' .. json.encode(subscription))
    end, {owner = self})
    pushNotifications.on('received', function(message)
        self:logMessage('Received', message)
    end, {owner = self})
    pushNotifications.on('opened', function(message)
        self:logMessage('Opened', message)
    end, {owner = self})
    self:log('Allow the notifications, subscribe, and send a message to the token from a server.')
end

scene.push(Sample.new())
