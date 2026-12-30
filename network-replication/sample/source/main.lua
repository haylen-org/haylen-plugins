-- The sample of the Network Replication plugin: up to eight boats collect the crates of a harbor. One app hosts the match on a WebSocket server on the port 7401 and decides its state, and the others join it at any moment with the address of that machine, from any platform, since the page of a browser joins too. Each player writes where its boat steers, the host moves every boat and tells who took a crate, and every other player shows the harbor a few steps late, so the boats move smoothly through latency and loss. The arrows, WASD, a gamepad stick or the touch stick steer the boat, and Space, the south button of a gamepad or the touch button sound its horn.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local net = require('haylen.net')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local networkReplication = require('network-replication')

local Sample = {}
Sample.__index = Sample

Sample.kPort = 7401
Sample.kPlayers = 8
Sample.kCrates = 14
Sample.kLeft = 160
Sample.kTop = 150
Sample.kWidth = 1600
Sample.kHeight = 760
Sample.kBoat = 34
Sample.kCrate = 18
Sample.kThrust = 0.32
Sample.kDrag = 0.96
Sample.kRing = 0.7
Sample.kColors = {'#FFF2B84B', '#FF58B4E8', '#FFFF8A84', '#FF8FD16A', '#FFC9A0FF', '#FF5FD6C4', '#FFFFD0E6', '#FFD8DEE8'}

-- What travels between the players. The owner of a boat writes where it steers, and the host writes everything else.
Sample.kTypes = {
    {
        name = 'boat',
        fields = {
            {name = 'position', kind = 'vec2', min = -100, max = 2000, precision = 0.05, interpolate = true, snapDistance = 300},
            {name = 'color', kind = 'integer', min = 1, max = Sample.kPlayers, initial = 1},
            {name = 'crates', kind = 'integer', min = 0, max = 9999, notify = true},
            {name = 'steer', kind = 'vec2', min = -1, max = 1, precision = 0.02, writer = 'owner'},
        },
    },
    {name = 'crate', fields = {{name = 'position', kind = 'vec2', min = -100, max = 2000, precision = 0.5}}},
}

-- What happens in a moment and leaves no state behind. A horn that arrives late means nothing, so nothing sends it again.
Sample.kCalls = {
    {name = 'collected'},
    {name = 'honk', caller = 'owner', reliable = false},
    {name = 'honked', reliable = false},
}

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
    self.random = m.random(os.time())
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
    if self.session.state == 'waiting' then
        self:endMatch(failure.message)
    end
end

function Sample:openSession()
    self.items = {}
    self.rings = {}
    self.boats = {}
    self.session = networkReplication.newSession({
        peer = self.peer,
        types = Sample.kTypes,
        calls = Sample.kCalls,
        step = function() self:step() end,
        accept = function() return self:accept() end,
    })

    local owner = {owner = self}
    self.session:on('started', function() self:startMatch() end, owner)
    self.session:on('joined', function(event) self:addBoat(event.player) end, owner)
    self.session:on('away', function(event) self:showNotice('Waiting for the player ' .. event.player .. ' to come back.') end, owner)
    self.session:on('returned', function() self:showNotice('') end, owner)
    self.session:on('left', function(event) self:removeBoat(event.player) end, owner)
    self.session:on('created', function(event) self:showItem(event.object, event.type) end, owner)
    self.session:on('removed', function(event) self.items[event.object] = nil end, owner)
    self.session:on('ended', function(ending) self:endMatch(ending.message) end, owner)
    self.session:onCall('collected', function(call) self:addRing(call.arguments.x, call.arguments.y, call.arguments.color) end, owner)
    self.session:onCall('honk', function(call) self.session:call('honked', {object = call.object}) end, owner)
    self.session:onCall('honked', function(call) self:hearHorn(call.object) end, owner)
    self.phase = 'playing'
    self:mountPlay()
end

function Sample:startMatch()
    if not self.session.isAuthority then
        self:showNotice('')
        return
    end
    self:addBoat(self.peer.localPlayer)
    for _ = 1, Sample.kCrates do
        self:addCrate()
    end
end

-- The host takes a player while the harbor has a color for its boat.
function Sample:accept()
    if #self.session:players() + 1 >= Sample.kPlayers then
        return false, 'The harbor is full, since the match holds ' .. Sample.kPlayers .. ' boats.'
    end
end

function Sample:randomPlace()
    return m.vec2(self.random:range(40, Sample.kWidth - 40), self.random:range(40, Sample.kHeight - 40))
end

-- Adds a boat for a player on the host, with the first color that no other boat has.
function Sample:addBoat(player)
    local color = 1
    for index = 1, Sample.kPlayers do
        local taken = false
        for _, boat in pairs(self.boats) do
            taken = taken or boat.color == index
        end
        if not taken then
            color = index
            break
        end
    end

    local boat = {type = 'boat', position = self:randomPlace(), velocity = m.vec2(0, 0), steer = m.vec2(0, 0), color = color, crates = 0}
    boat.object = self.session.replicator:addObject('boat', {owner = player})
    self.session.replicator:bind(boat.object, boat)
    self.boats[player] = boat
    self.items[boat.object] = boat
end

function Sample:removeBoat(player)
    local boat = self.boats[player]
    self.boats[player] = nil
    self.items[boat.object] = nil
    self.session.replicator:removeObject(boat.object)
end

function Sample:addCrate()
    local crate = {type = 'crate', position = self:randomPlace()}
    crate.object = self.session.replicator:addObject('crate')
    self.session.replicator:bind(crate.object, crate)
    self.items[crate.object] = crate
end

-- Shows an object that the host shares, whose fields the replicator writes into its table.
function Sample:showItem(object, kind)
    local item = {type = kind, object = object}
    self.session.replicator:bind(object, item)
    self.items[object] = item
end

-- Runs one step: this player steers its boat, and the host moves every boat.
function Sample:step()
    local boat = self:ownBoat()
    if boat then
        boat.steer = m.vec2(input.vector('steer'))
    end
    if self.session.isAuthority then
        for _, other in pairs(self.boats) do
            self:moveBoat(other)
        end
    end
end

function Sample:ownBoat()
    for object, item in pairs(self.items) do
        if item.type == 'boat' and self.session.replicator:owner(object) == self.peer.localPlayer then
            return item
        end
    end
    return nil
end

function Sample:moveBoat(boat)
    boat.velocity = (boat.velocity + boat.steer * Sample.kThrust) * Sample.kDrag
    local place = boat.position + boat.velocity
    boat.position = m.vec2(math.max(0, math.min(Sample.kWidth, place.x)), math.max(0, math.min(Sample.kHeight, place.y)))

    local taken = {}
    for object, item in pairs(self.items) do
        if item.type == 'crate' and (item.position - boat.position):length() < Sample.kBoat + Sample.kCrate then
            taken[#taken + 1] = object
        end
    end
    for _, object in ipairs(taken) do
        local place = self.items[object].position
        boat.crates = boat.crates + 1
        self.session:call('collected', {arguments = {x = place.x, y = place.y, color = boat.color}})
        self.session.replicator:removeObject(object)
        self.items[object] = nil
        self:addCrate()
    end
end

function Sample:addRing(x, y, color)
    self.rings[#self.rings + 1] = {x = x, y = y, color = Sample.kColors[color], time = 0}
end

function Sample:hearHorn(object)
    local boat = self.items[object]
    if boat then
        self:addRing(boat.position.x, boat.position.y, boat.color)
    end
end

function Sample:endMatch(message)
    if self.session == nil then
        return
    end
    self.session:close()
    self.session = nil
    self.peer:close()
    self.peer = nil
    self.server = nil
    self.socket = nil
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
        ui.label{text = 'A harbor over the network', font = 'title'},
        ui.label{text = 'Host a match on this machine, or join the match of another one by its address at any moment.', wrap = true},
        ui.row{gap = 16, wrap = true,
            ui.button{id = 'host', text = 'Host a match', onClick = function() self:host() end},
            ui.textField{id = 'address', value = self.address, placeholder = 'Address of the host', keyboard = 'url', autocapitalize = 'none', width = 420, onChange = function(event) self.address = event.value end},
            ui.button{id = 'join', text = 'Join', onClick = function() self:join(self.address) end},
        },
        ui.label{id = 'notice', text = self.notice, wrap = true},
    }}, {owner = self})
    self.gui:command('host', 'focus')
end

-- The match keeps a play area with the focus, so the directions of keyboards, gamepads and remotes reach the actions of the game, and touch controls for phones and tablets.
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
            ui.touchButton{action = 'horn', text = 'Horn', touchOnly = true},
        },
    }}, {owner = self})
end

function Sample:enter()
    input.defineAction({name = 'steer', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left', 'virtualStick:steer'}})
    input.defineAction({name = 'horn', type = 'button', bindings = {'key:space', 'button:south', 'virtual:horn'}})
    self:mountMenu()
end

function Sample:update(dt)
    if self.phase ~= 'playing' then
        return
    end
    self.session:update(dt)
    if self.phase ~= 'playing' then
        return
    end

    for index = #self.rings, 1, -1 do
        self.rings[index].time = self.rings[index].time + dt
        if self.rings[index].time > Sample.kRing then
            table.remove(self.rings, index)
        end
    end
    local boat = self.session.state == 'running' and self:ownBoat()
    if boat and input.pressed('horn') then
        self.session:call('honk', {object = boat.object})
    end
end

function Sample:exit()
    if self.session then
        self.session:close()
        self.peer:close()
    end
end

function Sample:render()
    if self.phase ~= 'playing' or self.session.state ~= 'running' then
        return
    end

    graphics2d.beginScreen()
    graphics2d.drawRect({Sample.kLeft, Sample.kTop, Sample.kWidth, Sample.kHeight}, '#FF1B4A63')
    graphics2d.drawRectOutline({Sample.kLeft, Sample.kTop, Sample.kWidth, Sample.kHeight}, 4, '#FFBFDDE8')
    for object, item in pairs(self.items) do
        local x = Sample.kLeft + item.position.x
        local y = Sample.kTop + item.position.y
        if item.type == 'crate' then
            graphics2d.drawRect({x - Sample.kCrate, y - Sample.kCrate, 2 * Sample.kCrate, 2 * Sample.kCrate}, '#FFB9804A')
            graphics2d.drawRectOutline({x - Sample.kCrate, y - Sample.kCrate, 2 * Sample.kCrate, 2 * Sample.kCrate}, 3, '#FF6E4526')
        else
            graphics2d.drawCircle(x, y, Sample.kBoat, Sample.kColors[item.color])
            if self.session.replicator:owner(object) == self.peer.localPlayer then
                graphics2d.drawRing(x, y, Sample.kBoat + 8, 4, '#FFFFFFFF')
            end
            graphics2d.drawText(nil, tostring(item.crates), x - 10, y - 18, {size = 32, color = '#FF10202E'})
        end
    end
    for _, ring in ipairs(self.rings) do
        graphics2d.drawRing(Sample.kLeft + ring.x, Sample.kTop + ring.y, Sample.kBoat + 120 * ring.time, 5, ring.color)
    end

    local readout = string.format('Player %d, ping %.0f ms, the view is %.1f steps behind', self.peer.localPlayer, self.session.roundTrip * 1000, self.session.viewDelay)
    graphics2d.drawText(nil, readout, Sample.kLeft, Sample.kTop + Sample.kHeight + 40, {size = 28})
end

scene.push(Sample.new())
