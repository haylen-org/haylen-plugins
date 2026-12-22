// The web module of the Web View plugin. A web view on the web is an `iframe` over the canvas. The pages of the package come from the service worker of the plugin, which asks this module for each file under the folder `haylen-webview/` of the site, so they share the origin of the app: the app runs scripts in them, goes back and forward in them and sees their address and title. A page of another site keeps all of that from the app, as browsers keep every frame of another origin, and exchanges messages only when it carries the script of `window.haylen` itself.
export default class WebViewPlugin {
    start(context) {
        this.context = context;
        this.frames = new Map();
        this.token = crypto.randomUUID();
        this.folder = new URL(`haylen-webview/${this.token}/`, document.baseURI);
        context.views.add("page", (request) => this.make(request));
        context.addHandler("load", (params) => this.frame(params).load(params.page));
        context.addHandler("back", (params) => this.frame(params).go(-1));
        context.addHandler("forward", (params) => this.frame(params).go(1));
        context.addHandler("reload", (params) => this.frame(params).reload());
        context.addHandler("stopLoading", (params) => this.frame(params).stopLoading());
        context.addHandler("post", (params) => this.frame(params).post(params.text));
        context.addHandler("evaluate", (params) => this.frame(params).evaluate(params.script));
        context.addHandler("respond", (params) => this.respond(params));
        context.addHandler("clearData", () => {
            throw WebViewPlugin.failure("A browser lets a page clear no cookies, cache or storage of other sites.", "unsupported");
        });
        window.addEventListener("message", (event) => this.receive(event));
        if (navigator.serviceWorker) {
            navigator.serviceWorker.addEventListener("message", (event) => this.request(event));
        }
    }

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // Makes the frame of a node once the service worker of the site serves the files of the package, which the frame of a page of the web does not wait for.
    async make(request) {
        if (request.params.page && !request.params.page.url) {
            try {
                await this.context.serviceWorker();
            } catch (error) {
                request.fail(`The pages of the package show only on a site with the service worker of the plugin: ${error.message}`);
                return null;
            }
        }
        const frame = new WebViewFrame(this, request);
        this.frames.set(request.id, frame);
        return frame.view();
    }

    frame(params) {
        const frame = this.frames.get(params.view);
        if (!frame) {
            throw WebViewPlugin.failure(`The web view ${params.view} shows no page, since its node left its GUI.`, "unavailable");
        }
        return frame;
    }

    // The address of a file of the package for the frame of a view, which the service worker serves.
    packageUrl(view, path) {
        return new URL(`${view}/${path.split("/").map((part) => encodeURIComponent(part)).join("/")}`, this.folder).href;
    }

    isPackage(url) {
        return url.startsWith(this.folder.href);
    }

    // Takes a request of the service worker for a file of a view that this page made.
    request(event) {
        const data = event.data;
        if (!data || data.haylenWebView !== "request" || data.token !== this.token) {
            return;
        }
        const frame = this.frames.get(data.view);
        const port = event.ports[0];
        if (!frame) {
            port.postMessage({ status: 410, type: "text/plain", bytes: null });
            return;
        }
        frame.serve(data.path, port);
    }

    respond(params) {
        const frame = this.frames.get(params.view);
        if (frame) {
            frame.respond(params.request, params.status, params.type, params.bytes);
        }
        return true;
    }

    receive(event) {
        for (const frame of this.frames.values()) {
            if (frame.receive(event)) {
                return;
            }
        }
    }
}

// The frame of one web view, with the settings that the Lua module checked: the origins that the frame opens, what happens to the others, the transparent background and the script of `window.haylen`.
class WebViewFrame {
    constructor(plugin, request) {
        this.plugin = plugin;
        this.request = request;
        this.settings = request.params;
        this.html = null;
        this.files = new Map();
        this.next = 0;
        this.element = document.createElement("iframe");
        this.element.setAttribute("sandbox", "allow-scripts allow-same-origin allow-forms allow-modals allow-popups allow-popups-to-escape-sandbox allow-downloads");
        this.element.style.cssText = `border:0;width:100%;height:100%;display:block;background:${this.settings.transparent ? "transparent" : "#ffffff"};`;
        this.element.addEventListener("load", () => this.loaded());
        request.send("attached", { view: request.id });
        this.load(this.settings.page || { url: "about:blank" });
    }

    view() {
        return {
            element: this.element,
            setParams: (params) => {
                this.settings = params;
            },
            dispose: () => this.dispose(),
        };
    }

    dispose() {
        for (const port of this.files.values()) {
            port.postMessage({ status: 410, type: "text/plain", bytes: null });
        }
        this.files.clear();
        this.plugin.frames.delete(this.request.id);
    }

    // Opens the page: an address of the web, a file of the package or the text of a page, which the service worker serves at the folder of its base.
    load(page) {
        let url = page.url;
        this.html = null;
        if (page.file !== undefined) {
            url = this.plugin.packageUrl(this.request.id, page.file);
        } else if (page.html !== undefined) {
            this.html = { text: page.html, path: page.base ? `${page.base}/` : "" };
            url = this.plugin.packageUrl(this.request.id, this.html.path);
        } else if (!this.allows(url)) {
            this.block(url);
            return true;
        }
        this.request.send("loadStarted", { url });
        this.element.src = url;
        return true;
    }

    // The window of a page of the package, which shares the origin of the app, or null for a page of another site.
    sameOriginWindow() {
        try {
            return this.element.contentWindow && this.element.contentWindow.location.href ? this.element.contentWindow : null;
        } catch {
            return null;
        }
    }

    sameOrigin(action) {
        const target = this.sameOriginWindow();
        if (!target) {
            throw WebViewPlugin.failure(`A browser lets the app ${action} no page of another site.`, "unsupported");
        }
        return target;
    }

    go(step) {
        this.sameOrigin("move through the history of").history.go(step);
        return true;
    }

    reload() {
        this.sameOrigin("reload").location.reload();
        return true;
    }

    stopLoading() {
        this.sameOrigin("stop the loading of").stop();
        return true;
    }

    post(text) {
        const target = this.element.contentWindow;
        if (target) {
            target.postMessage({ haylenWebView: text }, "*");
        }
        return true;
    }

    // Runs the wrapped script of `evaluateAsync` in a page of the package, whose text is the JSON of the value.
    evaluate(script) {
        const target = this.sameOrigin("run a script in");
        try {
            return { result: String(target.eval(script)) };
        } catch (error) {
            throw WebViewPlugin.failure(`The script failed in the page: ${error.message}`, "scriptFailed");
        }
    }

    // Reports the address, the title and the end of the loading of a page, which a page of another site tells only through the address that the frame opened.
    loaded() {
        const target = this.sameOriginWindow();
        const url = target ? target.location.href : this.element.src;
        this.request.send("urlChanged", { url });
        if (target && target.document) {
            this.request.send("titleChanged", { title: target.document.title });
        }
        this.request.send("loaded", { url });
    }

    // Takes the messages of the page of the frame that the list allows.
    receive(event) {
        if (event.source !== this.element.contentWindow) {
            return false;
        }
        if (!event.data || typeof event.data.haylenWebView !== "string") {
            return true;
        }
        const target = this.sameOriginWindow();
        const url = target ? target.location.href : this.element.src;
        if (target || this.allows(event.origin)) {
            this.request.send("message", { text: event.data.haylenWebView, url });
        }
        return true;
    }

    // Whether the frame opens an address of the web: every address without a list, or one whose origin the list holds.
    allows(address) {
        let url;
        try {
            url = new URL(address);
        } catch {
            return false;
        }
        if (["about:", "data:", "blob:"].includes(url.protocol)) {
            return true;
        }
        if (!this.settings.allow) {
            return url.protocol === "http:" || url.protocol === "https:";
        }
        const scheme = url.protocol.slice(0, -1);
        const port = url.port ? Number(url.port) : { http: 80, https: 443 }[scheme];
        return this.settings.allow.some((origin) => {
            const host = url.hostname.toLowerCase();
            const sameHost = host === origin.host || (origin.subdomains && host.endsWith(`.${origin.host}`));
            return origin.scheme === scheme && sameHost && (origin.port === undefined || origin.port === null || origin.port === port);
        });
    }

    // Refuses an address outside the list, and opens it in a tab of the browser when the view asks for it.
    block(url) {
        const opened = this.settings.external !== "block" && window.open(url, "_blank", "noopener") !== null;
        this.request.send("urlBlocked", { url, opened });
    }

    // Answers the service worker with the text of the page at the folder of its base, or asks the Lua of the app for a file of the package.
    serve(path, port) {
        if (this.html && path === this.html.path) {
            port.postMessage({ status: 200, type: "text/html", bytes: WebViewFrame.withScript(this.html.text, this.settings.script) });
            return;
        }
        this.next += 1;
        this.files.set(this.next, port);
        this.request.send("fileRequested", { request: this.next, path });
    }

    respond(id, status, type, bytes) {
        const port = this.files.get(id);
        if (!port) {
            return;
        }
        this.files.delete(id);
        let body = bytes ? new Uint8Array(bytes) : null;
        if (body && type === "text/html") {
            body = WebViewFrame.withScript(new TextDecoder().decode(body), this.settings.script);
        }
        port.postMessage({ status, type, bytes: body }, body ? [body.buffer] : []);
    }

    // The bytes of a page of the package with the script of `window.haylen` as its first script: right after the first opening tag of `head` or `html` or the doctype that it holds, so the page keeps its mode of rendering.
    static withScript(html, script) {
        const tag = `<script>${script}</script>`;
        const opening = /<head(\s[^>]*)?>|<html(\s[^>]*)?>|<!doctype[^>]*>/i.exec(html);
        const at = opening ? opening.index + opening[0].length : 0;
        return new TextEncoder().encode(html.slice(0, at) + tag + html.slice(at));
    }
}
