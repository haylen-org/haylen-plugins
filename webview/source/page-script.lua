-- The script that every page of a web view runs before its own scripts, which gives the page the object `window.haylen`: its `postMessage(value)` sends a JSON value to the Lua of the app, and its `message` event, which `addEventListener` hears, carries in `data` each value that the app sends. On Apple platforms, Android, Windows and Linux the native part adds it to every page, and on the web the service worker of the plugin adds it to the pages of the package and the page itself loads it from the site of the app.
return [[
class HaylenWebViewChannel extends EventTarget {
    static install(target) {
        if (target.haylen) {
            return;
        }
        Object.defineProperty(target, "haylen", { value: new HaylenWebViewChannel(target), enumerable: false });
    }

    constructor(target) {
        super();
        this.target = target;
        this.sink = HaylenWebViewChannel.findSink(target);
        if (!this.sink) {
            target.addEventListener("message", (event) => this.receiveFromParent(event));
        }
    }

    static findSink(target) {
        const handlers = target.webkit && target.webkit.messageHandlers;
        if (handlers && handlers.haylenWebView) {
            return (text) => handlers.haylenWebView.postMessage(text);
        }
        if (target.chrome && target.chrome.webview) {
            return (text) => target.chrome.webview.postMessage(text);
        }
        if (target.haylenWebView && typeof target.haylenWebView.postMessage === "function") {
            return (text) => target.haylenWebView.postMessage(text);
        }
        return null;
    }

    postMessage(value) {
        const text = JSON.stringify(value === undefined ? null : value);
        if (text === undefined) {
            throw new TypeError("The app takes JSON values from the page, which a function or a symbol is not.");
        }
        if (this.sink) {
            this.sink(text);
            return;
        }
        this.target.parent.postMessage({ haylenWebView: text }, "*");
    }

    deliver(text) {
        this.dispatchEvent(new MessageEvent("message", { data: JSON.parse(text) }));
    }

    receiveFromParent(event) {
        if (event.source !== this.target.parent || !event.data || typeof event.data.haylenWebView !== "string") {
            return;
        }
        this.deliver(event.data.haylenWebView);
    }
}

HaylenWebViewChannel.install(window);
]]
