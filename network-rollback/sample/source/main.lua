-- The sample of the Network Rollback plugin: two players push a ball into the goal of the other. One app hosts a WebSocket server on the port 7400 and the other joins it with the address of that machine, from any platform, since the page of a browser joins too. Each player moves at once with its own commands and predicts the commands of the other, and the plugin rolls the match back when a command of the other player arrives and differs. The arrows, WASD, a gamepad stick or the touch stick move the player, and Space, the south button of a gamepad or the touch button kick the ball.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local net = require('haylen.net')
local scene = require('haylen.scene')
local snapshots = require('haylen.snapshots')
local ui = require('haylen.ui')
local networkRollback = require('network-rollback')

local Sample = {}
Sample.__index = Sample

Sample.kPort = 7400
Sample.kPlayers = 2
Sample.kScale = 10
Sample.kFieldX = 160
Sample.kFieldY = 140
Sample.kFieldWidth = 16000
Sample.kFieldHeight = 8400
Sample.kGoalHalf = 1800
Sample.kPlayerRadius = 450
Sample.kBallRadius = 250
Sample.kLeft = 1
Sample.kRight = 2
Sample.kUp = 4
Sample.kDown = 8
Sample.kKick = 16
Sample.kColors = {'#FFF2B84B', '#FF58B4E8'}

function Sample.new()
    local self = setmetatable({phase = 'menu', flash = 0, notice = '', address = '127.0.0.1'}, Sample)
    self.state = {players = {{}, {}}, ball = {}, scores = {0, 0}}
    Sample.place(self.state)
    return self
end

-- Puts the players and the ball at their places of a kick-off.
function Sample.place(state)
    local middle = Sample.kFieldHeight // 2
    state.players[1] = {x = Sample.kFieldWidth // 4, y = middle, vx = 0, vy = 0}
    state.players[2] = {x = 3 * Sample.kFieldWidth // 4, y = middle, vx = 0, vy = 0}
    state.ball = {x = Sample.kFieldWidth // 2, y = middle, vx = 0, vy = 0}
end

function Sample.bit(command, mask)
    return (command & mask) ~= 0 and 1 or 0
end

-- Keeps a position inside the field and turns its velocity at a wall.
function Sample.wall(position, velocity, size)
    if position < 0 then
        return -position, -velocity
    end
    if position > size then
        return 2 * size - position, -velocity
    end
    return position, velocity
end

-- Runs one step of the match with the command of each player, in whole numbers alone, so every machine reaches the same state.
function Sample:step(_, commands)
    local state = self.state
    local ball = state.ball

    for slot, player in ipairs(state.players) do
        local command = commands[slot] ~= '' and string.byte(commands[slot]) or 0
        player.vx = (player.vx * 7) // 8 + (Sample.bit(command, Sample.kRight) - Sample.bit(command, Sample.kLeft)) * 14
        player.vy = (player.vy * 7) // 8 + (Sample.bit(command, Sample.kDown) - Sample.bit(command, Sample.kUp)) * 14
        player.x, player.vx = Sample.wall(player.x + player.vx, player.vx, Sample.kFieldWidth)
        player.y, player.vy = Sample.wall(player.y + player.vy, player.vy, Sample.kFieldHeight)

        local dx = ball.x - player.x
        local dy = ball.y - player.y
        if math.abs(dx) + math.abs(dy) < Sample.kPlayerRadius + Sample.kBallRadius then
            local push = Sample.bit(command, Sample.kKick) == 1 and 3 or 8
            ball.vx = ball.vx + dx // push
            ball.vy = ball.vy + dy // push
        end
    end

    ball.vx = math.max(-400, math.min(400, (ball.vx * 63) // 64))
    ball.vy = math.max(-400, math.min(400, (ball.vy * 63) // 64))
    ball.x = ball.x + ball.vx
    ball.y = ball.y + ball.vy
    ball.y, ball.vy = Sample.wall(ball.y, ball.vy, Sample.kFieldHeight)

    local inGoal = math.abs(ball.y - Sample.kFieldHeight // 2) < Sample.kGoalHalf
    if inGoal and (ball.x < 0 or ball.x > Sample.kFieldWidth) then
        local scorer = ball.x < 0 and 2 or 1
        state.scores[scorer] = state.scores[scorer] + 1
        Sample.place(state)
        -- The flash shows outside the simulation, so the steps that play again never show it twice.
        if not snapshots.resimulating() then
            self.flash = 0.6
        end
        return
    end
    ball.x, ball.vx = Sample.wall(ball.x, ball.vx, Sample.kFieldWidth)
end

-- The command of the local player in this frame, one byte of directions and the kick.
function Sample.readCommand()
    local dx, dy = input.vector('move')
    local command = 0
    if dx < -0.3 then
        command = command | Sample.kLeft
    elseif dx > 0.3 then
        command = command | Sample.kRight
    end
    if dy < -0.3 then
        command = command | Sample.kUp
    elseif dy > 0.3 then
        command = command | Sample.kDown
    end
    if input.down('kick') then
        command = command | Sample.kKick
    end
    return string.char(command)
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
    self:leave()
    self.server = net.newWebSocketServer({port = Sample.kPort})
    self.peer = self.server:addPeer()
    self.phase = 'waiting'
    self:showNotice('Waiting for a player on the port ' .. self.server.port .. ' of this machine.')
end

function Sample:join(address)
    self:leave()
    self.socket = net.connectWebSocket('ws://' .. address .. ':' .. Sample.kPort, {reconnect = true, owner = self})
    self.socket:on('error', function(failure) self:hearFailure(failure) end, {owner = self})
    self.peer = self.socket:addPeer()
    self.phase = 'waiting'
    self:showNotice('Joining the match at ' .. address .. '.')
end

-- Goes back to the menu when nobody answers at the address. A connection that is lost later comes back by itself, and the match waits for it.
function Sample:hearFailure(failure)
    if self.phase == 'waiting' then
        self:endMatch(failure.message)
    end
end

-- Waits until the peer reaches the other player, then starts the session of the match. A packet of the session that arrives with the join is safe to leave, since the session repeats its commands until the other player acknowledges them and pings again.
function Sample:waitForPlayer()
    for _, event in ipairs(self.peer:receive()) do
        if event.kind == 'joined' then
            if self.peer.localPlayer > Sample.kPlayers then
                self:endMatch('The match already has its two players.')
            else
                self:startMatch()
            end
            return
        end
    end
end

function Sample:startMatch()
    Sample.place(self.state)
    self.state.scores[1] = 0
    self.state.scores[2] = 0
    self.part = snapshots.addTable('game', self.state, {owner = self})
    self.session = networkRollback.newSession({
        peer = self.peer,
        players = {1, 2},
        step = function(step, commands) self:step(step, commands) end,
        minInputDelay = 1,
        maxInputDelay = 4,
        maxPrediction = 8,
        desync = 'end',
    })
    self.session:on('started', function() self:showNotice('') end, {owner = self})
    self.session:on('away', function(event) self:showNotice('Waiting for the player ' .. event.player .. ' to come back.') end, {owner = self})
    self.session:on('returned', function() self:showNotice('') end, {owner = self})
    self.session:on('stalled', function(event) self:showNotice('Waiting for the player ' .. table.concat(event.players, ', ') .. '.') end, {owner = self})
    self.session:on('resumed', function() self:showNotice('') end, {owner = self})
    self.session:on('ended', function(ending) self:endMatch(ending.message) end, {owner = self})
    self.phase = 'playing'
    self:mountPlay()
end

-- Closes the match that runs or waits, if any.
function Sample:leave()
    if self.session then
        self.session:close()
        self.part:disconnect()
    end
    if self.peer then
        self.peer:close()
    end
    self.session, self.part, self.peer, self.server, self.socket = nil, nil, nil, nil, nil
    self.phase = 'menu'
end

function Sample:endMatch(message)
    self:leave()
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
        ui.label{text = 'Rollback over the network', font = 'title'},
        ui.label{text = 'Host a match on this machine, or join the match of another one by its address.', wrap = true},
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
            ui.touchStick{action = 'move', touchOnly = true},
            ui.spacer{grow = 1},
            ui.touchButton{action = 'kick', text = 'Kick', touchOnly = true},
        },
    }}, {owner = self})
end

function Sample:enter()
    input.defineAction({name = 'move', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left', 'virtualStick:move'}})
    input.defineAction({name = 'kick', type = 'button', bindings = {'key:space', 'button:south', 'virtual:kick'}})
    self:mountMenu()
end

function Sample:update(dt)
    self.flash = math.max(0, self.flash - dt)
    if self.phase == 'waiting' then
        self:waitForPlayer()
    elseif self.phase == 'playing' then
        self.session:update(dt, Sample.readCommand())
    end
end

function Sample:exit()
    self:leave()
end

function Sample:render()
    if self.phase ~= 'playing' then
        return
    end

    local state = self.state
    local scale = Sample.kScale
    local x0 = Sample.kFieldX
    local y0 = Sample.kFieldY
    local width = Sample.kFieldWidth // scale
    local height = Sample.kFieldHeight // scale
    local goalTop = y0 + (Sample.kFieldHeight // 2 - Sample.kGoalHalf) // scale
    local goalHeight = 2 * Sample.kGoalHalf // scale

    graphics2d.beginScreen()
    graphics2d.drawRect({x0, y0, width, height}, self.flash > 0 and '#FF2E6B45' or '#FF1F4A30')
    graphics2d.drawRectOutline({x0, y0, width, height}, 4, '#FFE8F0E0')
    graphics2d.drawLine(x0 + width / 2, y0, x0 + width / 2, y0 + height, 3, '#80E8F0E0')
    graphics2d.drawRect({x0 - 24, goalTop, 24, goalHeight}, Sample.kColors[2])
    graphics2d.drawRect({x0 + width, goalTop, 24, goalHeight}, Sample.kColors[1])

    for slot, player in ipairs(state.players) do
        graphics2d.drawCircle(x0 + player.x / scale, y0 + player.y / scale, Sample.kPlayerRadius / scale, Sample.kColors[slot])
        if slot == self.session.slot then
            graphics2d.drawRing(x0 + player.x / scale, y0 + player.y / scale, Sample.kPlayerRadius / scale + 8, 4, '#FFFFFFFF')
        end
    end
    graphics2d.drawCircle(x0 + state.ball.x / scale, y0 + state.ball.y / scale, Sample.kBallRadius / scale, '#FFFFFFFF')

    local session = self.session
    graphics2d.drawText(nil, state.scores[1] .. ' : ' .. state.scores[2], x0 + width / 2 - 60, y0 + height + 24, {size = 56})
    local readout = string.format('Delay %d steps, ping %.0f ms, %d rollbacks, the last one %d steps', session.inputDelay, session.roundTrip * 1000, session.rollbacks, session.lastRollback)
    graphics2d.drawText(nil, readout, x0, y0 + height + 40, {size = 28})
end

scene.push(Sample.new())
