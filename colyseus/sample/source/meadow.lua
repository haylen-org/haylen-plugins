-- The scene of a meadow: it joins the room of the server while it loads, predicts the runner of this player, smooths the others and shows what the server tells.
local async = require('async')
local colyseus = require('colyseus')
local input = require('haylen.input')
local localNetwork = require('local-network')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local MeadowView = require('meadow-view')
local RunnerMotion = require('runner-motion')

local Meadow = {}
Meadow.__index = Meadow

-- The correction past which the runner jumps to the place that the server gives it, instead of gliding there.
Meadow.kSnap = 300

-- Makes the scene of the meadow at the address of a server. The function `onEnd` hears the sentence that tells why the meadow closed.
function Meadow.new(address, name, onEnd)
    return setmetatable({address = address, name = name, onEnd = onEnd, wantsDash = false, finished = false}, Meadow)
end

function Meadow:load()
    -- The server of a sample runs on this machine or on the local network, which Android 17 opens only to an app that the person allowed. A platform without this permission answers with a failure and needs none.
    local permission = localNetwork.requestPermissionAsync():await()
    if permission == 'denied' then
        error('The meadow needs the local network, which the person keeps from this app.', 0)
    end

    local client = colyseus.Client.new('ws://' .. self.address, {owner = self})
    local room, message = client:joinOrCreate('meadow', {name = self.name}, {owner = self}):await()
    if room == nil then
        error(string.format('The meadow at "%s" did not open. %s', self.address, message), 0)
    end

    -- The first state follows the join.
    if room.state.runners == nil then
        local arrived, resolve = async.deferred()
        room:onStateChange(resolve, {owner = self, once = true})
        room:onLeave(resolve, {owner = self, once = true})
        arrived:await()
    end
    if not room.connected then
        error(string.format('The meadow at "%s" closed while it opened.', self.address), 0)
    end
    self.room = room
end

function Meadow:enter()
    self:mountInterface()
    self:predictRunners()
    self:listen()
end

function Meadow:predictRunners()
    local room = self.room
    self.input = room:input()
    self.predict = colyseus.Predict.get(room)
    self.predict:attachAll('runners', {x = 'lerp', y = 'lerp'})
    local mine = room.state.runners:get(room.sessionId)
    self.me = self.predict:reconciler(mine, {
        input = self.input,
        step = function(ctx, runner, command) self:step(ctx, runner, command) end,
        fields = {'x', 'y', 'rest'},
        snap = Meadow.kSnap,
    })
    -- A firefly that this player reaches leaves the meadow at once and comes back when the server does not confirm the catch.
    self.caught = self.predict:defineEvent({
        uniqueBy = function(firefly) return firefly.id end,
        confirmOn = {collection = 'fireflies', event = 'remove'},
        onPredict = function(firefly) self.view:addSpark(firefly.x, firefly.y) end,
    })
    self.view = MeadowView.new(self.predict, mine, self.me, self.caught)
end

-- Moves the runner of this player by one input, as the server does with the same input.
function Meadow:step(ctx, runner, command)
    RunnerMotion.step(runner, command, ctx.dt)
    if ctx.isReplay then
        return
    end
    for id, firefly in self.room.state.fireflies:entries() do
        if RunnerMotion.areNear(runner, firefly, RunnerMotion.kReach) then
            ctx:predict(self.caught, {id = id, x = firefly.x, y = firefly.y})
        end
    end
end

function Meadow:listen()
    local room = self.room
    local options = {owner = self}
    local callbacks = colyseus.Callbacks.get(room)
    callbacks:listen('secondsLeft', function(seconds)
        local text = room.state.resting and 'Next round in %d' or 'Time left %d'
        self.gui:set('time', {text = string.format(text, seconds)})
    end, true, options)
    callbacks:listen('resting', function(resting)
        if not resting then
            self:showNotice('')
        end
    end, false, options)

    room:onMessage('bump', function(bump)
        self:showNotice(string.format('%s scattered %d of the fireflies of %s.', bump.by, bump.count, bump.to))
    end, options)
    room:onMessage('roundOver', function(ending)
        self:showNotice(string.format('%s won the round with %d fireflies.', table.concat(ending.names, ' and '), ending.score))
    end, options)

    room:onDrop(function() self:showNotice('The connection dropped. Joining the meadow again.') end, options)
    room:onReconnect(function() self:showNotice('') end, options)
    room:onLeave(function(code) self:finish(string.format('The meadow closed with the code %d.', code)) end, options)
end

function Meadow:showNotice(text)
    self.gui:set('notice', {text = text})
end

-- Goes back to the menu, which ends this scene, and with it the room that the scene owns.
function Meadow:finish(ending)
    if self.finished then
        return
    end
    self.finished = true
    self.onEnd(ending)
    scene.pop()
end

-- The play area has the focus, so the directions of keyboards, gamepads and remotes reach the actions of the game, and touch controls serve phones and tablets.
function Meadow:mountInterface()
    self.gui = ui.mount(ui.safeArea{ui.column{
        grow = 1,
        onCancel = function() self:finish('You left the meadow.') end,
        ui.row{padding = 16, gap = 24,
            ui.button{id = 'leave', text = 'Leave', onClick = function() self:finish('You left the meadow.') end},
            ui.label{id = 'time', text = ''},
            ui.label{id = 'notice', text = '', grow = 1, wrap = true},
        },
        ui.playArea{id = 'field', grow = 1, autofocus = true},
        ui.row{padding = 32,
            ui.touchStick{action = 'move', touchOnly = true},
            ui.spacer{grow = 1},
            ui.touchButton{action = 'dash', text = 'Dash', touchOnly = true},
        },
    }}, {owner = self})
end

function Meadow:update(dt)
    -- A press between two steps waits for the next one.
    self.wantsDash = self.wantsDash or input.pressed('dash')
    local steps = self.predict:tick()
    for _ = 1, steps do
        self:sendInput()
    end
    self.view:update(dt)
end

-- The direction travels in hundredths, so the client and the server step with the same whole numbers.
function Meadow:sendInput()
    local dx, dy = input.vector('move')
    local data = self.input.data
    data.x = math.floor(dx * 100 + 0.5)
    data.y = math.floor(dy * 100 + 0.5)
    data.dash = self.wantsDash
    self.input:send()
    self.wantsDash = false
end

function Meadow:render()
    self.view:draw(self.room.state)
end

function Meadow:exit()
    self.predict:dispose()
end

return Meadow
