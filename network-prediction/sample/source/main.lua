-- The sample of the Network Prediction plugin: up to six hovercraft push one ball into two goals. One app hosts the match on a WebSocket server on the port 7402 and decides where everything is, and the others join it at any moment with the address of that machine, from any platform, since the page of a browser joins too. Every player sees its craft and the ball react to its stick at once, whatever the latency to the host, and the readout tells how often its prediction was corrected. The arrows, WASD, a gamepad stick or the touch stick steer the craft.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local net = require('haylen.net')
local scene = require('haylen.scene')
local snapshots = require('haylen.snapshots')
local ui = require('haylen.ui')
local networkPrediction = require('network-prediction')
local Field = require('field')

local Sample = {}
Sample.__index = Sample

Sample.kPort = 7402
Sample.kPlayers = 6
Sample.kLeft = 160
Sample.kTop = 150
Sample.kColors = {'#FFF2B84B', '#FF58B4E8', '#FFFF8A84', '#FF8FD16A', '#FFC9A0FF', '#FF5FD6C4'}

function Sample.new()
    return setmetatable({phase = 'menu', notice = '', address = '127.0.0.1'}, Sample)
end

function Sample:showNotice(text)
    print(text)
    self.notice = text
    if self.gui then
        self.gui:set('notice', {text = text})
    end
end

function Sample:host()
    if haylen.platform == 'web' then
        self:showNotice('The page of a browser accepts no connections, so it joins a match that an app on another platform hosts.')
        return
    end
    self.server = net.newWebSocketServer({port = Sample.kPort})
    self.peer = self.server:addPeer()
    self:openSession()
    self:showNotice('Other players join on the port ' .. self.server.port .. ' of this machine.')
end

function Sample:join(address)
    self.socket = net.connectWebSocket('ws://' .. address .. ':' .. Sample.kPort, {reconnect = true, owner = self})
    self.socket:on('error', function(failure) self:hearFailure(failure) end, {owner = self})
    self.peer = self.socket:addPeer()
    self:openSession()
    self:showNotice('Joining the match at ' .. address .. '.')
end

-- Goes back to the menu when nobody answers at the address. A connection that is lost later comes back by itself, and the match waits for it.
function Sample:hearFailure(failure)
    if self.session.match.state == 'waiting' then
        self:endMatch(failure.message)
    end
end

-- The snapshots of the engine keep the items that this machine moves itself, for the steps that play again. The crafts of the other players come from the host alone, so no snapshot takes them back.
function Sample:openSession()
    self.items = {}
    self.crafts = {}
    self.predicted = {}
    self.stateConnection = snapshots.addTable('field', self.predicted, {owner = self})
    self.session = networkPrediction.newSession({
        peer = self.peer,
        types = Field.kTypes,
        predicted = {'ball'},
        commandSize = Field.kCommandSize,
        step = function(_, commands) self:step(commands) end,
        accept = function() return self:accept() end,
    })

    local owner = {owner = self}
    self.session:on('started', function() self:startMatch() end, owner)
    self.session:on('joined', function(event) self:addCraft(event.player) end, owner)
    self.session:on('away', function(event) self:showNotice('Waiting for the player ' .. event.player .. ' to come back.') end, owner)
    self.session:on('returned', function() self:showNotice('') end, owner)
    self.session:on('left', function(event) self:removeCraft(event.player) end, owner)
    self.session:on('created', function(event) self:showItem(event.object, event.type) end, owner)
    self.session:on('removed', function(event) self:hideItem(event.object) end, owner)
    self.session:on('ended', function(ending) self:endMatch(ending.message) end, owner)
    self.phase = 'playing'
    self:mountPlay()
end

function Sample:startMatch()
    if not self.session.isAuthority then
        self:showNotice('')
        return
    end
    self.ball = self:addItem('ball', {position = m.vec2(Field.kWidth / 2, Field.kHeight / 2), velocity = m.vec2(0, 0)})
    self.score = self:addItem('score', {left = 0, right = 0})
    self:addCraft(self.peer.localPlayer)
end

-- The host takes a player while the field has a color for its craft.
function Sample:accept()
    if #self.session.match:players() + 1 >= Sample.kPlayers then
        return false, 'The field is full, since the match holds ' .. Sample.kPlayers .. ' players.'
    end
end

function Sample:addItem(kind, state, owner)
    local object = self.session.match.replicator:addObject(kind, {owner = owner})
    local names = {}
    for name in pairs(state) do
        names[#names + 1] = name
    end
    state.type = kind
    state.player = owner
    self.items[object] = state
    self.session:bind(object, state, names)
    return object
end

-- Adds a craft for a player on the host, with the first color that no other craft has.
function Sample:addCraft(player)
    local isTaken = {}
    for _, object in pairs(self.crafts) do
        isTaken[self.items[object].color] = true
    end
    local color = 1
    while isTaken[color] do
        color = color + 1
    end
    local place = m.vec2(color % 2 == 1 and 300 or Field.kWidth - 300, 120 * color)
    self.crafts[player] = self:addItem('craft', {position = place, velocity = m.vec2(0, 0), color = color}, player)
end

function Sample:removeCraft(player)
    local object = self.crafts[player]
    self.crafts[player] = nil
    self.items[object] = nil
    self.session.match.replicator:removeObject(object)
end

-- Shows an object that the host shares. The session writes its fields into the table, the ones that this player predicts and the ones that the host sends alike.
function Sample:showItem(object, kind)
    local item = {type = kind, player = self.session.match.replicator:owner(object)}
    self.items[object] = item
    if kind == 'ball' or item.player == self.peer.localPlayer then
        self.predicted[object] = item
    end
    self.session:bind(object, item, Sample.namesOf(kind))
end

function Sample:hideItem(object)
    self.items[object] = nil
    self.predicted[object] = nil
end

function Sample.namesOf(kind)
    local names = {}
    for _, described in ipairs(Field.kTypes) do
        for _, field in ipairs(described.name == kind and described.fields or {}) do
            names[#names + 1] = field.name
        end
    end
    return names
end

-- Runs one step on every machine. The host alone counts a goal and puts the ball back, which the players then see as a jump.
function Sample:step(commands)
    Field.step(self.items, commands)
    local side = self.session.isAuthority and Field.goalOf(self.items[self.ball])
    if side then
        local score = self.items[self.score]
        local winner = side == 'left' and 'right' or 'left'
        score[winner] = score[winner] + 1
        local ball = self.items[self.ball]
        ball.position = m.vec2(Field.kWidth / 2, Field.kHeight / 2)
        ball.velocity = m.vec2(0, 0)
    end
end

function Sample:closeMatch()
    self.session:close()
    self.stateConnection:disconnect()
    self.peer:close()
    self.session = nil
    self.peer = nil
    self.server = nil
    self.socket = nil
end

function Sample:endMatch(message)
    if self.session == nil then
        return
    end
    self:closeMatch()
    self.phase = 'menu'
    self:mountMenu()
    self:showNotice(message)
end

function Sample:mountMenu()
    if self.gui then
        self.gui:close()
    end
    self.gui = ui.mount(ui.safeArea{ui.column{
        gap = 24,
        padding = 48,
        ui.label{text = 'Hovercraft over the network', font = 'title'},
        ui.label{text = 'Push the ball into the goal of the other side. Host a match on this machine, or join the match of another one by its address at any moment.', wrap = true},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'host', text = 'Host a match', onClick = function() self:host() end},
            ui.textField{id = 'address', value = self.address, placeholder = 'Address of the host', keyboard = 'url', autocapitalize = 'none', width = 420, onChange = function(event) self.address = event.value end},
            ui.button{id = 'join', text = 'Join', onClick = function() self:join(self.address) end},
        },
        ui.label{id = 'notice', text = self.notice, wrap = true},
    }}, {owner = self})
    self.gui:command('host', 'focus')
end

-- The match keeps a play area with the focus, so the directions of keyboards, gamepads and remotes reach the actions of the game, and a touch stick for phones and tablets.
function Sample:mountPlay()
    self.gui:close()
    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        ui.row{padding = 16, gap = 16,
            ui.button{id = 'leave', text = 'Leave', onClick = function() self:endMatch('You left the match.') end},
            ui.label{id = 'notice', text = '', grow = 1},
        },
        ui.playArea{id = 'field', grow = 1, autofocus = true},
        ui.row{padding = 32,
            ui.touchStick{action = 'steer', touchOnly = true},
            ui.spacer{grow = 1},
        },
    }}, {owner = self})
end

function Sample:enter()
    input.defineAction({name = 'steer', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left', 'virtualStick:steer'}})
    self:mountMenu()
end

function Sample:update(dt)
    if self.phase == 'playing' then
        self.session:update(dt, Field.command(input.vector('steer')))
    end
end

function Sample:exit()
    if self.session then
        self:closeMatch()
    end
end

function Sample:render()
    if self.phase ~= 'playing' or self.session.match.state ~= 'running' then
        return
    end

    graphics2d.beginScreen()
    self:drawField()
    for object, item in pairs(self.items) do
        if item.type == 'score' then
            graphics2d.drawText(nil, item.left .. ' : ' .. item.right, Sample.kLeft + Field.kWidth / 2 - 40, Sample.kTop - 60, {size = 48})
        else
            self:drawItem(object, item)
        end
    end

    local readout = 'This machine hosts the match, so it decides where everything is.'
    if not self.session.isAuthority then
        readout = string.format('Ping %.0f ms, %d steps ahead of the host, %d corrections', self.session.match.roundTrip * 1000, self.session.lead, self.session.corrections)
    end
    graphics2d.drawText(nil, readout, Sample.kLeft, Sample.kTop + Field.kHeight + 40, {size = 28})
end

function Sample:drawField()
    local goalTop = Sample.kTop + (Field.kHeight - Field.kGoal) / 2
    graphics2d.drawRect({Sample.kLeft, Sample.kTop, Field.kWidth, Field.kHeight}, '#FF1B4A63')
    graphics2d.drawRectOutline({Sample.kLeft, Sample.kTop, Field.kWidth, Field.kHeight}, 4, '#FFBFDDE8')
    graphics2d.drawRing(Sample.kLeft + Field.kWidth / 2, Sample.kTop + Field.kHeight / 2, 120, 4, '#FF3F7A96')
    graphics2d.drawRect({Sample.kLeft - 24, goalTop, 24, Field.kGoal}, '#FF58B4E8')
    graphics2d.drawRect({Sample.kLeft + Field.kWidth, goalTop, 24, Field.kGoal}, '#FFFF8A84')
end

-- Draws an item where the session shows it, between two steps and with a correction still fading, and never where its last step left it.
function Sample:drawItem(object, item)
    local place = self.session:view(object, 'position') + m.vec2(Sample.kLeft, Sample.kTop)
    if item.type == 'ball' then
        graphics2d.drawCircle(place.x, place.y, Field.kBall, '#FFF4F1E6')
        return
    end
    graphics2d.drawCircle(place.x, place.y, Field.kCraft, Sample.kColors[item.color])
    if item.player == self.peer.localPlayer then
        graphics2d.drawRing(place.x, place.y, Field.kCraft + 8, 4, '#FFFFFFFF')
    end
end

scene.push(Sample.new())
