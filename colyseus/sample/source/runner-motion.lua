-- The motion of a runner in one step, which `server/runner-motion.mjs` repeats line by line with the same values, so the prediction of this client reaches the place that the server computes.
local RunnerMotion = {}

RunnerMotion.kWidth = 1600
RunnerMotion.kHeight = 900
RunnerMotion.kRadius = 36
RunnerMotion.kReach = 50
RunnerMotion.kSpeed = 360
RunnerMotion.kDashSpeed = 1000
RunnerMotion.kDashSteps = 6
RunnerMotion.kRestSteps = 45

function RunnerMotion.step(runner, command, dt)
    if runner.rest > 0 then
        runner.rest = runner.rest - 1
    elseif command.dash then
        runner.rest = RunnerMotion.kRestSteps
    end

    local speed = RunnerMotion.isDashing(runner.rest) and RunnerMotion.kDashSpeed or RunnerMotion.kSpeed
    local length = math.max(100, math.sqrt(command.x * command.x + command.y * command.y))
    runner.x = RunnerMotion.keepInside(runner.x + command.x / length * speed * dt, RunnerMotion.kWidth)
    runner.y = RunnerMotion.keepInside(runner.y + command.y / length * speed * dt, RunnerMotion.kHeight)
end

function RunnerMotion.isDashing(rest)
    return rest > RunnerMotion.kRestSteps - RunnerMotion.kDashSteps
end

function RunnerMotion.keepInside(place, size)
    return math.min(math.max(place, RunnerMotion.kRadius), size - RunnerMotion.kRadius)
end

function RunnerMotion.areNear(a, b, distance)
    local dx = a.x - b.x
    local dy = a.y - b.y
    return dx * dx + dy * dy < distance * distance
end

return RunnerMotion
