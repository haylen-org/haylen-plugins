-- The simulation of the sample: hovercraft that slide over a field and push one ball. The host and every player run the same step on the objects that they hold, so it reads nothing but the state and the commands.
local m = require('haylen.math')

local Field = {}

Field.kWidth = 1600
Field.kHeight = 760
Field.kGoal = 260
Field.kCraft = 36
Field.kBall = 26
Field.kThrust = 0.45
Field.kCraftDrag = 0.95
Field.kBallDrag = 0.985
Field.kBounce = 0.8

-- A command holds the two directions of the stick in a byte each.
Field.kCommandSize = 2

-- What travels between the players. The velocities travel too, since the step of a player that corrects itself starts from them.
Field.kTypes = {
    {
        name = 'craft',
        fields = {
            {name = 'position', kind = 'vec2', min = -100, max = 1700, precision = 0.01, interpolate = true, snapDistance = 300},
            {name = 'velocity', kind = 'vec2', min = -60, max = 60, precision = 0.001},
            {name = 'color', kind = 'integer', min = 1, max = 6, initial = 1},
        },
    },
    {
        name = 'ball',
        fields = {
            {name = 'position', kind = 'vec2', min = -100, max = 1700, precision = 0.01, interpolate = true, snapDistance = 300},
            {name = 'velocity', kind = 'vec2', min = -60, max = 60, precision = 0.001},
        },
    },
    {name = 'score', fields = {{name = 'left', kind = 'integer', min = 0, max = 999}, {name = 'right', kind = 'integer', min = 0, max = 999}}},
}

function Field.command(x, y)
    return string.char(math.floor(x * 100 + 0.5) + 128, math.floor(y * 100 + 0.5) + 128)
end

-- Reads a command, which on the host comes from another machine, so a direction longer than the stick allows shrinks to its reach.
function Field.steer(command)
    if #command < Field.kCommandSize then
        return m.vec2(0, 0)
    end
    local x, y = string.byte(command, 1, 2)
    local steer = m.vec2((x - 128) / 100, (y - 128) / 100)
    return steer:length() > 1 and steer:normalized() or steer
end

-- Moves every craft whose command is known and the ball by one step.
function Field.step(items, commands)
    local ball
    for _, item in pairs(items) do
        if item.type == 'ball' then
            ball = item
        end
    end
    for _, craft in ipairs(Field.listCrafts(items, commands)) do
        craft.velocity = (craft.velocity + Field.steer(commands[craft.player]) * Field.kThrust) * Field.kCraftDrag
        craft.position = craft.position + craft.velocity
        Field.keepInside(craft, Field.kCraft, false)
        if ball then
            Field.push(ball, craft)
        end
    end
    if ball then
        ball.velocity = ball.velocity * Field.kBallDrag
        ball.position = ball.position + ball.velocity
        Field.keepInside(ball, Field.kBall, true)
    end
end

-- Lists the crafts that move in this step in the order of their players, so every machine moves them in the same order.
function Field.listCrafts(items, commands)
    local crafts = {}
    for _, item in pairs(items) do
        if item.type == 'craft' and commands[item.player] then
            crafts[#crafts + 1] = item
        end
    end
    table.sort(crafts, function(first, second) return first.player < second.player end)
    return crafts
end

function Field.push(ball, craft)
    local way = ball.position - craft.position
    local distance = way:length()
    local reach = Field.kBall + Field.kCraft
    if distance >= reach then
        return
    end
    local normal = distance > 0 and way / distance or m.vec2(1, 0)
    ball.position = craft.position + normal * reach
    local speed = (craft.velocity - ball.velocity):dot(normal)
    if speed > 0 then
        ball.velocity = ball.velocity + normal * (speed * (1 + Field.kBounce))
    end
end

-- Bounces an item off the walls. The ball alone passes through the goals in the middle of the left and the right wall.
function Field.keepInside(item, radius, passesGoals)
    local place, velocity = item.position, item.velocity
    local isAtGoal = passesGoals and math.abs(place.y - Field.kHeight / 2) < Field.kGoal / 2 - radius
    local x = isAtGoal and place.x or m.clamp(place.x, radius, Field.kWidth - radius)
    local y = m.clamp(place.y, radius, Field.kHeight - radius)
    item.velocity = m.vec2(x == place.x and velocity.x or -velocity.x * Field.kBounce, y == place.y and velocity.y or -velocity.y * Field.kBounce)
    item.position = m.vec2(x, y)
end

-- Returns the side whose goal the ball passed, or nothing.
function Field.goalOf(ball)
    if ball.position.x < -Field.kBall then
        return 'left'
    end
    return ball.position.x > Field.kWidth + Field.kBall and 'right' or nil
end

return Field
