// Web part of the Local Network plugin: the permission `localNetwork`, which a browser with Local Network Access names `local-network` in the Permissions API. A page has no API that finds or advertises the services of the local network, so `pickService` and `advertise` fail with the code `unsupported`. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin, after the module of the System Permissions plugin, which adds and asks for the permissions.
import Permissions from "haylen-plugin:system-permissions";

export default class LocalNetworkPlugin {
    static kNoServices = "A web page finds and advertises no service of the local network, since browsers give pages no API of DNS-SD.";

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // A browser shows its local network prompt when the page first reaches an address of the local network, and offers no call that shows it, so a request answers the state that the browser holds.
    static async currentState() {
        try {
            return (await navigator.permissions.query({ name: "local-network" })).state;
        } catch {
            return "unknown";
        }
    }

    static noServices() {
        throw LocalNetworkPlugin.failure(LocalNetworkPlugin.kNoServices, "unsupported");
    }

    start(context) {
        Permissions.add(context, { name: "localNetwork", capability: "the local network", query: "local-network", request: LocalNetworkPlugin.currentState });

        context.addHandler("reset", () => null);
        context.addHandler("pickService", LocalNetworkPlugin.noServices);
        context.addHandler("advertise", LocalNetworkPlugin.noServices);
        context.addHandler("stopAdvertising", () => null);
    }
}
