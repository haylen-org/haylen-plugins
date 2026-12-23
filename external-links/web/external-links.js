// Web part of the External Links plugin. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin.
export default class ExternalLinksPlugin {
    start(context) {
        context.addHandler("open", (params) => ExternalLinksPlugin.open(params));
    }

    // Answers `external-links.open` with `true` once the url opened in a new tab. A browser opens a tab only shortly after an input of the person, such as a click or a key, and tells only that it blocked one, which fails with the code `denied`.
    static open(params) {
        const opened = window.open(params.url, "_blank");
        if (!opened) {
            throw Object.assign(new Error("The browser blocked the new tab, because it opens one only shortly after an input of the person, such as a click or a key."), { code: "denied" });
        }
        opened.opener = null;
        return true;
    }
}
