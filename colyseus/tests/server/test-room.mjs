import { CloseCode, Room, ServerError } from "@colyseus/core";
import { TestInput, TestState } from "./test-state.mjs";

// The room of the tests, which answers each message with what the server read, changes its state when a client asks for it and ends a connection in every way that a server does.
export class TestRoom extends Room {
    // The milliseconds between two values of the field that travels in unreliable patches.
    static kBeat = 50;

    state = new TestState();

    inputs = this.defineInput(TestInput);

    messages = {
        echo: (client, message) => client.send("echo", message),
        nothing: (client, message) => client.send("nothing", { arrived: message === undefined }),
        date: (client, message) => client.send("date", { read: message.at instanceof Date ? message.at.getTime() : -1, at: new Date(1700000000123) }),
        undefined: (client) => client.send("undefined", { missing: undefined, list: [1, undefined, 3] }),
        add: (client, message) => message.a + message.b,
        refuse: (client, message, context) => context.reject({ reason: "full" }),
        fail: () => {
            throw new Error("The handler of the test failed.");
        },
        silent: () => new Promise(() => {}),
        change: () => this.state.change(),
        clear: () => this.state.clear(),
        fault: (client) => client.error(999, "A fault of the test."),
        drop: (client) => client.leave(CloseCode.MAY_TRY_RECONNECT),
        end: (client) => client.leave(4321)
    };

    static onAuth(token, options) {
        if (options.refuse) {
            throw new ServerError(403, "The test refuses this client.");
        }

        return { token: token ?? "none" };
    }

    onCreate() {
        this.state.fill();
        this.onMessage(7, (client, message) => client.send(8, message));
        this.onMessageBytes("bytes", (client, message) => client.sendBytes("bytes", message));
        this.setTimestep(() => this.readInputs(), 20);
        this.clock.setInterval(() => this.state.beat++, TestRoom.kBeat);
    }

    onJoin(client, options, auth) {
        this.state.players.set(client.sessionId, String(options.name ?? auth.token));
    }

    async onDrop(client) {
        await this.allowReconnection(client, 10);
    }

    onLeave(client) {
        this.state.players.delete(client.sessionId);
    }

    // Tells each client the inputs that the room took from it.
    readInputs() {
        for (const client of this.clients) {
            for (const input of this.inputs.get(client.sessionId)) {
                client.send("input", { step: input.step, x: input.x, jump: input.jump });
            }
        }
    }
}
