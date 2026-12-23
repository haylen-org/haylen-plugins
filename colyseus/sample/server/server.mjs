import { Server } from "@colyseus/core";
import { WebSocketTransport } from "@colyseus/ws-transport";
import { MeadowRoom } from "./meadow-room.mjs";

// The server of the sample, which gives every player a seat in a meadow. The variables `HOST` and `PORT` name the address that it listens on, the port 2567 of this machine alone by default.
class SampleServer {
    static async run() {
        const host = process.env.HOST ?? "127.0.0.1";
        const port = Number(process.env.PORT ?? 2567);
        const server = new Server({ transport: new WebSocketTransport(), greet: false });
        server.define("meadow", MeadowRoom);
        await server.listen(port, host);
        console.log("The meadow is open at \"" + host + ":" + port + "\".");
    }
}

await SampleServer.run();
