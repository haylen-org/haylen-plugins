// The motion of a runner in one step, which `source/runner-motion.lua` repeats line by line with the same values, so the prediction of the client reaches the place that the server computes.
export class RunnerMotion {
    static kWidth = 1600;
    static kHeight = 900;
    static kRadius = 36;
    static kReach = 50;
    static kSpeed = 360;
    static kDashSpeed = 1000;
    static kDashSteps = 6;
    static kRestSteps = 45;

    static step(runner, command, dt) {
        if (runner.rest > 0) {
            runner.rest -= 1;
        } else if (command.dash) {
            runner.rest = RunnerMotion.kRestSteps;
        }

        const speed = RunnerMotion.isDashing(runner.rest) ? RunnerMotion.kDashSpeed : RunnerMotion.kSpeed;
        const length = Math.max(100, Math.sqrt(command.x * command.x + command.y * command.y));
        runner.x = RunnerMotion.keepInside(runner.x + command.x / length * speed * dt, RunnerMotion.kWidth);
        runner.y = RunnerMotion.keepInside(runner.y + command.y / length * speed * dt, RunnerMotion.kHeight);
    }

    static isDashing(rest) {
        return rest > RunnerMotion.kRestSteps - RunnerMotion.kDashSteps;
    }

    static keepInside(place, size) {
        return Math.min(Math.max(place, RunnerMotion.kRadius), size - RunnerMotion.kRadius);
    }

    static areNear(a, b, distance) {
        const dx = a.x - b.x;
        const dy = a.y - b.y;
        return dx * dx + dy * dy < distance * distance;
    }
}
