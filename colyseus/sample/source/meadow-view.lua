-- Draws the meadow: the field at night, the fireflies with their glow, the runners with their names and fireflies, and the sparks of what this player caught.
local graphics2d = require('haylen.graphics2d')
local RunnerMotion = require('runner-motion')

local MeadowView = {}
MeadowView.__index = MeadowView

MeadowView.kColors = {'#FFF2B84B', '#FF58B4E8', '#FFE8788A', '#FF9BD66B'}
MeadowView.kField = {0, 0, RunnerMotion.kWidth, RunnerMotion.kHeight}
MeadowView.kGlow = {blend = 'additive'}
MeadowView.kLabel = {size = 26, anchor = {0.5, 1}, outlineWidth = 3, outlineColor = '#C0101E16'}
MeadowView.kSparkSeconds = 0.4

-- The distance that a runner moves before its eyes follow, so they rest while it stands.
MeadowView.kTurn = 0.5

-- Makes the view of a prediction, with the runner of this player in the state, its rollback and the channel of the fireflies that it caught.
function MeadowView.new(predict, mine, me, caught)
    local camera = graphics2d.newCamera()
    camera.position = {RunnerMotion.kWidth / 2, RunnerMotion.kHeight / 2}
    return setmetatable({predict = predict, mine = mine, me = me, caught = caught, camera = camera, time = 0, sparks = {}, looks = setmetatable({}, {__mode = 'k'})}, MeadowView)
end

function MeadowView:addSpark(x, y)
    self.sparks[#self.sparks + 1] = {x = x, y = y, age = 0}
end

function MeadowView:update(dt)
    self.time = self.time + dt
    for index = #self.sparks, 1, -1 do
        local spark = self.sparks[index]
        spark.age = spark.age + dt
        if spark.age > MeadowView.kSparkSeconds then
            table.remove(self.sparks, index)
        end
    end
end

function MeadowView:draw(state)
    graphics2d.beginWorld(self.camera)
    graphics2d.drawRect(MeadowView.kField, '#FF1C3A2A')
    graphics2d.drawRectOutline(MeadowView.kField, 6, '#FF2E5A40')

    for id, firefly in state.fireflies:entries() do
        if not self.caught:has(id) then
            self:drawFirefly(firefly)
        end
    end
    for _, runner in state.runners:entries() do
        self:drawRunner(runner)
    end
    for _, spark in ipairs(self.sparks) do
        local share = spark.age / MeadowView.kSparkSeconds
        graphics2d.drawRing(spark.x, spark.y, 16 + 60 * share, 6 * (1 - share), '#80FFE58A', MeadowView.kGlow)
    end
end

-- Each firefly glows at a pace of its own, which its place gives.
function MeadowView:drawFirefly(firefly)
    local pulse = 0.5 + 0.5 * math.sin(self.time * 3 + firefly.x)
    graphics2d.drawCircle(firefly.x, firefly.y, 26 + 8 * pulse, '#28FFE58A', MeadowView.kGlow)
    graphics2d.drawCircle(firefly.x, firefly.y, 14 + 3 * pulse, '#50FFE58A', MeadowView.kGlow)
    graphics2d.drawCircle(firefly.x, firefly.y, 6, '#FFFFF6C8')
end

function MeadowView:drawRunner(runner)
    local x = self.predict:value(runner, 'x')
    local y = self.predict:value(runner, 'y')
    local look = self:follow(runner, x, y)
    local radius = RunnerMotion.kRadius
    local color = MeadowView.kColors[runner.color + 1]
    local isMine = runner == self.mine
    local rest = isMine and self.me.state.rest or runner.rest

    graphics2d.drawEllipse(x, y + radius, radius, radius * 0.3, '#50000000')
    if RunnerMotion.isDashing(rest) then
        graphics2d.drawCircle(x - look.dx * 44, y - look.dy * 44, radius * 0.7, '#60FFFFFF', MeadowView.kGlow)
        graphics2d.drawCircle(x - look.dx * 22, y - look.dy * 22, radius * 0.9, '#60FFFFFF', MeadowView.kGlow)
    end
    graphics2d.drawCircle(x, y, radius, color)
    graphics2d.drawRing(x, y, radius, 4, '#FF101E16')
    for _, side in ipairs({-1, 1}) do
        local eyeX = x + side * 13 + look.dx * 8
        local eyeY = y - 6 + look.dy * 8
        graphics2d.drawCircle(eyeX, eyeY, 9, '#FFFFFFFF')
        graphics2d.drawCircle(eyeX + look.dx * 4, eyeY + look.dy * 4, 4, '#FF101E16')
    end

    -- The ring around the runner of this player closes as its next dash gets ready.
    if isMine then
        local ready = 1 - rest / RunnerMotion.kRestSteps
        graphics2d.drawArc(x, y, radius + 12, 5, -math.pi / 2, -math.pi / 2 + 2 * math.pi * ready, '#FFFFFFFF')
    end
    if look.score ~= runner.score then
        look.score = runner.score
        look.label = string.format('%s  %d', runner.name, runner.score)
    end
    graphics2d.drawText(nil, look.label, x, y - radius - 18, MeadowView.kLabel)
end

-- Returns what the view keeps of a runner: the direction that it looks at, the way it last moved, and its label.
function MeadowView:follow(runner, x, y)
    local look = self.looks[runner]
    if look == nil then
        look = {x = x, y = y, dx = 0, dy = 1}
        self.looks[runner] = look
    end
    local dx = x - look.x
    local dy = y - look.y
    local distance = math.sqrt(dx * dx + dy * dy)
    if distance > MeadowView.kTurn then
        look.dx = dx / distance
        look.dy = dy / distance
        look.x = x
        look.y = y
    end
    return look
end

return MeadowView
