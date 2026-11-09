// Web part of the Links plugin. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin.
export default class LinksPlugin {
    start(context) {
        context.addHandler("open", (params) => LinksPlugin.open(params));
    }

    // Answers `links.open` with `true` once the url opened in a new tab. A browser opens a tab only shortly after an input of the person, such as a click or a key, and tells only that it blocked one, which fails with the code `denied`.
    static open(params) {
        const opened = window.open(params.url, "_blank");
        if (!opened) {
            throw Object.assign(new Error("The browser blocked the new tab, because it opens one only shortly after an input of the person, such as a click or a key."), { code: "denied" });
        }
        opened.opener = null;
        return true;
    }
}
