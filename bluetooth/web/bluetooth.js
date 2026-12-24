// Web part of the Bluetooth plugin, built on Web Bluetooth. A page never scans by itself: the browser shows its chooser of nearby devices, the person picks one, and the page reaches only that device and only the services that the scan named. So `scan` opens the chooser, sends the device that the person picked as one `found` event, and gives its answer once the chooser closes, and the browser shows the chooser only right after a press of the person.
import Permissions from "haylen-plugin:system-permissions";

export default class BluetoothPlugin {
    // The properties of a characteristic that the app sees, which the properties of Web Bluetooth name the same way.
    static kProperties = ["read", "write", "writeWithoutResponse", "notify", "indicate"];

    static kNeeds = { secureContext: true, api: "navigator.bluetooth", permissionsPolicy: "bluetooth" };

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // The page reaches a device through the chooser of each scan, which is how the person allows it, so the page holds the permission wherever the browser has a Bluetooth adapter.
    static async availability() {
        if (await navigator.bluetooth.getAvailability()) {
            return "granted";
        }
        return { state: "unsupported", message: "This device has no Bluetooth adapter that the browser reaches." };
    }

    // An empty list of Lua crosses the bridge as an empty object.
    static texts(params, key) {
        const value = params[key];
        if (Array.isArray(value)) {
            return value;
        }
        if (value !== null && typeof value === "object" && Object.keys(value).length === 0) {
            return [];
        }
        throw BluetoothPlugin.failure(`The call needs "${key}" as a list of strings.`, "invalidParams");
    }

    static properties(characteristic) {
        return BluetoothPlugin.kProperties.filter((property) => characteristic.properties[property]);
    }

    // Web Bluetooth fails with a `DOMException`, whose number is no code of the bridge, so such an error fails the call with `code` and the message of the browser, and a failure of the plugin keeps its own code.
    static described(error, code) {
        if (typeof error.code === "string") {
            return error;
        }
        return BluetoothPlugin.failure(`The browser answered with an error: ${error.message}`, code);
    }

    static key(params) {
        return `${params.id}/${params.service}/${params.characteristic}`;
    }

    static bytes(view) {
        return new Uint8Array(view.buffer.slice(view.byteOffset, view.byteOffset + view.byteLength));
    }

    start(context) {
        this.context = context;
        this.devices = new Map();
        // The ids of the devices that the app connected, and what each of them notifies, by the key of its characteristic.
        this.connections = new Set();
        this.listeners = new Map();
        context.on("appStopping", () => this.close());

        Permissions.add(context, { name: "bluetooth", capability: "Bluetooth", needs: BluetoothPlugin.kNeeds, check: BluetoothPlugin.availability, request: BluetoothPlugin.availability });

        this.handle("scan", (params) => this.scan(params));
        // The chooser of the browser is the scan, which ends once the person picks a device or closes it.
        context.addHandler("stopScan", () => ({}));
        this.handle("connect", (params, signal) => this.connect(params, signal), "connectFailed");
        context.addHandler("disconnect", (params) => this.disconnect(params));
        this.handle("services", (params) => this.services(params));
        this.handle("characteristics", (params) => this.characteristics(params));
        this.handle("read", (params) => this.read(params));
        this.handle("write", (params) => this.write(params));
        this.handle("subscribe", (params) => this.subscribe(params));
        this.handle("unsubscribe", (params) => this.unsubscribe(params));
    }

    // Answers `bluetooth.<method>` once the app holds the permission, and fails an error of the browser with the code `failed`, or `connectFailed` for a connection.
    handle(method, body, code = "failed") {
        this.context.addHandler(method, async (params, { signal }) => {
            await Permissions.require(this.context, "bluetooth");
            if (signal.aborted) {
                throw BluetoothPlugin.failure("The app gave the call up.", "cancelled");
            }
            try {
                return await body(params, signal);
            } catch (error) {
                throw BluetoothPlugin.described(error, code);
            }
        });
    }

    device(id) {
        const found = this.devices.get(id);
        if (!found) {
            throw BluetoothPlugin.failure(`No device has the id "${id}". Scan for it first.`, "unknownDevice");
        }
        return found;
    }

    connected(id) {
        const found = this.device(id);
        if (!found.gatt.connected) {
            throw BluetoothPlugin.failure(`The device "${id}" is not connected. Connect to it first.`, "notConnected");
        }
        return found;
    }

    async service(params) {
        const server = this.connected(params.id).gatt;
        try {
            return await server.getPrimaryService(params.service);
        } catch {
            throw BluetoothPlugin.failure(`The device has no service "${params.service}" among the services that the scan named.`, "unknownService");
        }
    }

    async characteristic(params) {
        const found = await this.service(params);
        try {
            return await found.getCharacteristic(params.characteristic);
        } catch {
            throw BluetoothPlugin.failure(`The service "${params.service}" has no characteristic "${params.characteristic}".`, "unknownCharacteristic");
        }
    }

    // The services that the scan names are the only ones that the page may reach on the device, so a scan without services finds every device and reaches none of its services.
    async scan(params) {
        const services = BluetoothPlugin.texts(params, "services");
        const filters = services.map((uuid) => ({ services: [uuid] }));
        const options = services.length > 0 ? { filters, optionalServices: services } : { acceptAllDevices: true };
        let picked = null;
        try {
            picked = await navigator.bluetooth.requestDevice(options);
        } catch (error) {
            if (error.name === "NotFoundError") {
                return {};
            }
            if (error.name === "SecurityError") {
                throw BluetoothPlugin.failure("The browser shows its chooser of devices only right after a press of the person, so scan from the press of a button.", "notAllowed");
            }
            throw BluetoothPlugin.failure(`The browser did not scan: ${error.message}`, "scanFailed");
        }

        if (!this.devices.has(picked.id)) {
            this.devices.set(picked.id, picked);
            picked.addEventListener("gattserverdisconnected", () => this.disconnected(picked.id));
        }
        this.context.emit("found", { id: picked.id, name: picked.name ?? null, services: [] }, { batched: true });
        return {};
    }

    // A connection that the app gives up, with a cancel or a timeout, stops its attempt.
    async connect(params, signal) {
        const found = this.device(params.id);
        const abandon = () => {
            if (!this.connections.has(found.id)) {
                found.gatt.disconnect();
            }
        };
        signal.addEventListener("abort", abandon, { once: true });
        await found.gatt.connect();
        this.connections.add(found.id);
        return { id: found.id, name: found.name ?? null };
    }

    // The page stops the plugin when the runtime ends or the page unloads for good.
    stop() {
        this.close();
    }

    // Ends every connection of the app that stops, also one that still starts, of which the next app hears nothing.
    close() {
        this.connections.clear();
        for (const found of this.devices.values()) {
            this.forget(found.id);
            found.gatt.disconnect();
        }
    }

    // The characteristics of a connection end with it, so the app subscribes to them again after the next one.
    forget(id) {
        for (const [key, { found, listener }] of this.listeners) {
            if (key.startsWith(`${id}/`)) {
                this.listeners.delete(key);
                found.removeEventListener("characteristicvaluechanged", listener);
            }
        }
    }

    disconnected(id) {
        this.forget(id);
        if (this.connections.delete(id)) {
            this.context.emit("disconnected", { id, reason: "The connection ended." });
        }
    }

    disconnect(params) {
        const found = this.devices.get(params.id);
        if (found && found.gatt.connected) {
            found.gatt.disconnect();
        }
        return {};
    }

    async services(params) {
        const services = await this.connected(params.id).gatt.getPrimaryServices();
        return services.map((service) => service.uuid);
    }

    async characteristics(params) {
        const found = await this.service(params);
        const characteristics = await found.getCharacteristics();
        return characteristics.map((each) => ({ uuid: each.uuid, properties: BluetoothPlugin.properties(each) }));
    }

    async read(params) {
        const found = await this.characteristic(params);
        return { value: BluetoothPlugin.bytes(await found.readValue()) };
    }

    async write(params) {
        const found = await this.characteristic(params);
        if (params.response) {
            await found.writeValueWithResponse(params.value);
        } else {
            await found.writeValueWithoutResponse(params.value);
        }
        return {};
    }

    async subscribe(params) {
        const found = await this.characteristic(params);
        if (!found.properties.notify && !found.properties.indicate) {
            throw BluetoothPlugin.failure(`The characteristic "${params.characteristic}" neither notifies nor indicates.`, "notSupported");
        }

        const key = BluetoothPlugin.key(params);
        if (!this.listeners.has(key)) {
            const listener = () => {
                const change = { id: params.id, service: params.service, characteristic: params.characteristic, value: BluetoothPlugin.bytes(found.value) };
                this.context.emit("changed", change, { batched: true });
            };
            found.addEventListener("characteristicvaluechanged", listener);
            this.listeners.set(key, { found, listener });
        }
        await found.startNotifications();
        return {};
    }

    async unsubscribe(params) {
        const key = BluetoothPlugin.key(params);
        const subscription = this.listeners.get(key);
        if (subscription) {
            this.listeners.delete(key);
            subscription.found.removeEventListener("characteristicvaluechanged", subscription.listener);
            await subscription.found.stopNotifications();
        }
        return {};
    }
}
