import { Room } from "@colyseus/core";
import { Firefly, MeadowState, MoveInput, Runner } from "./meadow-state.mjs";
import { RunnerMotion } from "./runner-motion.mjs";

// A meadow where four runners gather fireflies until the round ends. A dash into another runner scatters some of the fireflies that it holds, and robots run in the seats that no player takes. The server alone decides everything that counts.
export class MeadowRoom extends Room {
    static kSeats = 4;
    static kStepsPerSecond = 30;
    static kRoundSeconds = 60;
    static kRestSeconds = 8;
    static kFireflies = 14;
    static kScattered = 3;
    static kRobotPace = 45;
    static kLongestName = 16;
    static kReconnectionSeconds = 20;

    // The steps that a player may catch up on after a pause of the network, which also bounds how far a client that sends too many inputs gets.
    static kMostCatchUp = 8;

    maxClients = MeadowRoom.kSeats;

    state = new MeadowState();

    inputs = this.defineInput(MoveInput, { sanitize: { x: [-100, 100], y: [-100, 100] } });

    robots = new Set();

    // The inputs that each player may still spend, which grow by one with every step.
    budgets = new Map();

    madeFireflies = 0;

    onCreate() {
        this.fillSeats();
        this.startRound();
        this.setFixedTimestep((context) => this.step(context.dt), MeadowRoom.kStepsPerSecond);
        this.clock.setInterval(() => this.countDown(), 1000);
    }

    onJoin(client, options) {
        const [robot] = this.robots;
        const color = this.state.runners.get(robot).color;
        this.robots.delete(robot);
        this.state.runners.delete(robot);
        this.budgets.set(client.sessionId, MeadowRoom.kMostCatchUp);
        this.addRunner(client.sessionId, MeadowRoom.readName(options?.name), color);
    }

    // Keeps the seat of a player whose connection dropped, whose runner waits where it stands.
    async onDrop(client) {
        await this.allowReconnection(client, MeadowRoom.kReconnectionSeconds);
    }

    onLeave(client) {
        this.state.runners.delete(client.sessionId);
        this.budgets.delete(client.sessionId);
        this.fillSeats();
    }

    // The name comes from the client, so only a short text is one.
    static readName(name) {
        const text = typeof name === "string" ? name.trim().slice(0, MeadowRoom.kLongestName).trim() : "";
        return text === "" ? "Player" : text;
    }

    fillSeats() {
        const taken = new Set([...this.state.runners.values()].map((runner) => runner.color));
        for (let color = 0; color < MeadowRoom.kSeats; color++) {
            if (!taken.has(color)) {
                const robot = "robot-" + (color + 1);
                this.robots.add(robot);
                this.addRunner(robot, "Robot " + (color + 1), color);
            }
        }
    }

    // Each seat starts in a corner of its own.
    addRunner(id, name, color) {
        const runner = new Runner();
        runner.name = name;
        runner.color = color;
        runner.score = 0;
        runner.x = RunnerMotion.kWidth * (color % 2 === 0 ? 0.25 : 0.75);
        runner.y = RunnerMotion.kHeight * (color < 2 ? 0.25 : 0.75);
        runner.rest = 0;
        this.state.runners.set(id, runner);
    }

    startRound() {
        this.state.resting = false;
        this.state.secondsLeft = MeadowRoom.kRoundSeconds;
        for (const runner of this.state.runners.values()) {
            runner.score = 0;
        }
        this.addFireflies();
    }

    endRound() {
        this.state.resting = true;
        this.state.secondsLeft = MeadowRoom.kRestSeconds;
        this.state.fireflies.clear();

        const runners = [...this.state.runners.values()];
        const score = Math.max(...runners.map((runner) => runner.score));
        const names = runners.filter((runner) => runner.score === score).map((runner) => runner.name);
        this.broadcast("roundOver", { names, score });
    }

    countDown() {
        this.state.secondsLeft -= 1;
        if (this.state.secondsLeft > 0) {
            return;
        }

        if (this.state.resting) {
            this.startRound();
        } else {
            this.endRound();
        }
    }

    step(dt) {
        for (const [id, runner] of this.state.runners.entries()) {
            for (const command of this.takeCommands(id, runner)) {
                RunnerMotion.step(runner, command, dt);
                this.gather(runner);
            }
        }
        if (!this.state.resting) {
            this.bump();
            this.addFireflies();
        }
    }

    takeCommands(id, runner) {
        if (this.robots.has(id)) {
            return [this.steerRobot(runner)];
        }

        const budget = Math.min(this.budgets.get(id) + 1, MeadowRoom.kMostCatchUp);
        const commands = this.inputs.get(id).take(budget);
        this.budgets.set(id, budget - commands.length);
        return commands;
    }

    // A robot walks to the firefly closest to it, slower than a player runs.
    steerRobot(runner) {
        let closest = null;
        let shortest = Infinity;
        for (const firefly of this.state.fireflies.values()) {
            const distance = Math.hypot(firefly.x - runner.x, firefly.y - runner.y);
            if (distance < shortest) {
                closest = firefly;
                shortest = distance;
            }
        }
        if (closest === null) {
            return { x: 0, y: 0, dash: false };
        }

        const pace = MeadowRoom.kRobotPace / Math.max(shortest, 1);
        return { x: (closest.x - runner.x) * pace, y: (closest.y - runner.y) * pace, dash: false };
    }

    gather(runner) {
        for (const [key, firefly] of [...this.state.fireflies.entries()]) {
            if (RunnerMotion.areNear(runner, firefly, RunnerMotion.kReach)) {
                this.state.fireflies.delete(key);
                runner.score += 1;
            }
        }
    }

    // A dash that hits another runner ends there and scatters fireflies of that runner around it.
    bump() {
        const runners = [...this.state.runners.values()];
        for (const runner of runners.filter((runner) => RunnerMotion.isDashing(runner.rest))) {
            const hit = runners.find((other) => other !== runner && RunnerMotion.areNear(runner, other, 2 * RunnerMotion.kRadius));
            if (hit === undefined) {
                continue;
            }

            runner.rest = RunnerMotion.kRestSteps - RunnerMotion.kDashSteps;
            const count = Math.min(hit.score, MeadowRoom.kScattered);
            hit.score -= count;
            for (let index = 0; index < count; index++) {
                const angle = Math.random() * 2 * Math.PI;
                this.addFirefly(hit.x + 160 * Math.cos(angle), hit.y + 160 * Math.sin(angle));
            }
            if (count > 0) {
                this.broadcast("bump", { by: runner.name, to: hit.name, count });
            }
        }
    }

    addFireflies() {
        while (this.state.fireflies.size < MeadowRoom.kFireflies) {
            this.addFirefly(Math.random() * RunnerMotion.kWidth, Math.random() * RunnerMotion.kHeight);
        }
    }

    addFirefly(x, y) {
        const firefly = new Firefly();
        firefly.x = Math.round(RunnerMotion.keepInside(x, RunnerMotion.kWidth));
        firefly.y = Math.round(RunnerMotion.keepInside(y, RunnerMotion.kHeight));
        this.madeFireflies += 1;
        this.state.fireflies.set(String(this.madeFireflies), firefly);
    }
}
