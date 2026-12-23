import { fork } from "node:child_process";
import { fileURLToPath } from "node:url";
import { Server, matchMaker } from "@colyseus/core";
import { H3Transport } from "@colyseus/h3-transport";
import { WebSocketTransport } from "@colyseus/ws-transport";
import express from "express";
import { TestRoom } from "./test-room.mjs";

// The server of the tests of the plugin: a process with the transport `ws` on the port 2567, and one with the transport `h3` on the port 2568, whose seats a client also asks for over plain HTTP on the port 2569, since no device trusts the certificate that the server signs for itself.
class TestServer {
    // The largest message in bytes, since the transport `ws` closes a connection above 4 KB by default.
    static kLargestMessage = 1048576;

    static kPorts = { ws: 2567, h3: 2568, seats: 2569 };

    // Runs the transport of the first argument, or each one in a process of its own without it. The variable `HOST` names the address that the server listens on, this machine alone by default.
    static async run(transport) {
        if (transport === undefined) {
            fork(fileURLToPath(import.meta.url), ["ws"]);
            fork(fileURLToPath(import.meta.url), ["h3"]);
            return;
        }

        const host = process.env.HOST ?? "127.0.0.1";
        if (transport === "h3") {
            await TestServer.runWebTransport(host);
        } else {
            await TestServer.listen(new WebSocketTransport({ maxPayload: TestServer.kLargestMessage }), TestServer.kPorts.ws, host);
        }

        console.log("The test server listens with the transport \"" + transport + "\" on " + host + ".");
    }

    static async runWebTransport(host) {
        // The transport then signs a certificate of its own instead of asking `mkcert` for one, which adds its authority to the machine.
        process.env.H3_SELF_SIGNED = "1";
        const transport = new H3Transport({ app: express() });
        await TestServer.listen(transport, TestServer.kPorts.h3, host);

        const seats = express();
        seats.post("/seats/:room", async (request, response) => {
            const reservation = await matchMaker.create(request.params.room, { name: "seat" });
            // A page of another origin asks for a seat too.
            response.set("Access-Control-Allow-Origin", "*");
            response.json({ ...reservation, fingerprint: transport.fingerprint });
        });
        seats.listen(TestServer.kPorts.seats, host);
    }

    static async listen(transport, port, host) {
        const server = new Server({ transport, greet: false });
        server.define("test", TestRoom).filterBy(["key"]);
        await server.listen(port, host);
    }
}

await TestServer.run(process.argv[2]);
