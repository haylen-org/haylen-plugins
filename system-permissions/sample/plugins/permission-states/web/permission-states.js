// Web part of the local plugin of the sample. It adds a permission of every state through the System Permissions plugin, whose permission `asked` is the permission of notifications of the browser, which shows its prompt, and answers `use` once the page holds the permission that the call names.
import Permissions from "haylen-plugin:system-permissions";

export default class PermissionStatesPlugin {
    // A permission whose state never changes, which a request answers without a prompt.
    static fixed(name, state) {
        return {
            name,
            capability: "the permission \"" + name + "\" of the sample",
            check: () => state,
            request: () => state,
        };
    }

    // The browser names a permission that the person has not decided yet `default`.
    static async requestNotifications() {
        const answer = await Notification.requestPermission();
        return answer === "default" ? "prompt" : answer;
    }

    start(context) {
        this.context = context;
        Permissions.add(context, PermissionStatesPlugin.fixed("held", "granted"));
        Permissions.add(context, { name: "asked", capability: "notifications", needs: { api: "Notification" }, query: "notifications", request: PermissionStatesPlugin.requestNotifications });
        Permissions.add(context, PermissionStatesPlugin.fixed("refused", "denied"));
        Permissions.add(context, PermissionStatesPlugin.fixed("untold", "unknown"));
        Permissions.add(context, { ...PermissionStatesPlugin.fixed("absent", "unsupported"), unavailable: () => "The sample has the permission \"absent\" on no device." });

        context.addHandler("use", (params) => this.use(params));
    }

    async use(params) {
        await Permissions.require(this.context, params.name);
        return "The plugin used the permission \"" + params.name + "\".";
    }
}
