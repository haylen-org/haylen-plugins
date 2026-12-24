-- The simulation of the tests: players that a command of one byte moves and a ball that they kick, in whole numbers alone, with a generator of random numbers inside the state, so a restore draws the same numbers again.
local snapshots = require('haylen.snapshots')

local Game = {}
Game.__index = Game

Game.kSize = 10000
Game.kLeft = 1
Game.kRight = 2
Game.kUp = 4
Game.kDown = 8
Game.kKick = 16

function Game.new(players)
    local state = {seed = 12345, ball = {x = 5000, y = 5000, vx = 40, vy = -25}, players = {}, scores = {}}
    for slot = 1, players do
        state.players[slot] = {x = slot * 1500, y = 2000 + slot * 700, vx = 0, vy = 0}
        state.scores[slot] = 0
    end
    return setmetatable({state = state, steps = 0, resimulated = 0, unmarked = 0, commandsByStep = {}, log = {}}, Game)
end

function Game.bit(command, mask)
    return (command & mask) ~= 0 and 1 or 0
end

-- Moves a value inside the field and turns its velocity at a wall.
function Game.bounce(position, velocity)
    position = position + velocity
    if position < 0 then
        return -position, -velocity
    end
    if position > Game.kSize then
        return 2 * Game.kSize - position, -velocity
    end
    return position, velocity
end

-- Runs one step with the command of every player, as the option `step` of a session does. The marks of the engine tell whether the step plays for the first time, and a game marked `broken` changes a score in every step, which the other players do not, so the match desyncs.
function Game:step(step, commands)
    if not snapshots.simulating() then
        self.unmarked = self.unmarked + 1
    end
    if snapshots.resimulating() then
        self.resimulated = self.resimulated + 1
    end
    self.steps = self.steps + 1

    local copy = {}
    for slot, command in ipairs(commands) do
        copy[slot] = command
    end
    self.commandsByStep[step] = copy
    self:advance(commands)
    if self.broken then
        self.state.scores[1] = self.state.scores[1] + 1
    end
end

-- The whole state as one text, which two games in the same state write alike.
function Game:describe()
    local state = self.state
    local parts = {state.seed, state.ball.x, state.ball.y, state.ball.vx, state.ball.vy}
    for slot, player in ipairs(state.players) do
        table.move({player.x, player.y, player.vx, player.vy, state.scores[slot]}, 1, 5, #parts + 1, parts)
    end
    return table.concat(parts, ' ')
end

-- Joins snapshots as a part that writes the state of each step into the log of the game, which the tests compare after the match. The table of the state is a part of its own, so this one takes nothing back.
function Game:join(states)
    states:addTable('game', self.state)
    states:add('log', {
        save = function(_, step)
            self.log[step] = self:describe()
            return 0
        end,
        restore = function() end,
    })
end

function Game:advance(commands)
    local state = self.state
    local ball = state.ball
    state.seed = (state.seed * 1103515245 + 12345) % 2147483648

    for slot, player in ipairs(state.players) do
        local command = commands[slot] ~= '' and string.byte(commands[slot]) or 0
        player.vx = (player.vx * 7) // 8 + (Game.bit(command, Game.kRight) - Game.bit(command, Game.kLeft)) * 12
        player.vy = (player.vy * 7) // 8 + (Game.bit(command, Game.kDown) - Game.bit(command, Game.kUp)) * 12
        player.x, player.vx = Game.bounce(player.x, player.vx)
        player.y, player.vy = Game.bounce(player.y, player.vy)

        local near = math.abs(player.x - ball.x) + math.abs(player.y - ball.y) < 1500
        if near and Game.bit(command, Game.kKick) == 1 then
            ball.vx = ball.vx + (ball.x - player.x) // 50 + state.seed % 7 - 3
            ball.vy = ball.vy + (ball.y - player.y) // 50
            state.scores[slot] = state.scores[slot] + 1
        end
    end

    ball.vx = math.max(-200, math.min(200, ball.vx))
    ball.vy = math.max(-200, math.min(200, ball.vy))
    ball.x, ball.vx = Game.bounce(ball.x, ball.vx)
    ball.y, ball.vy = Game.bounce(ball.y, ball.vy)
end

return Game
