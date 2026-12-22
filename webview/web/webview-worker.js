// The part of the plugin in the one service worker of the site, which serves the files of the package to the pages of the web views under the folder `haylen-webview/` of the site. It asks the page of the app that made the view, which reads the file through the Lua of the app, since the package of a release is encrypted and no page reads it directly.
class HaylenWebViewWorker {
    static kWaitMilliseconds = 30000;

    static install(scope) {
        scope.addEventListener("fetch", (event) => HaylenWebViewWorker.fetch(scope, event));
    }

    // Answers the requests of the folder of the web views, as `haylen-webview/<token of the page>/<view>/<path>`, and leaves every other request to the network.
    static fetch(scope, event) {
        const url = new URL(event.request.url);
        const folder = new URL("haylen-webview/", scope.registration.scope);
        if (url.origin !== folder.origin || !url.pathname.startsWith(folder.pathname)) {
            return;
        }
        const parts = url.pathname.slice(folder.pathname.length).split("/");
        const token = parts[0];
        const view = Number(parts[1]);
        const path = parts.slice(2).map((part) => decodeURIComponent(part)).join("/");
        event.respondWith(HaylenWebViewWorker.ask(scope, token, view, path));
    }

    // Asks every page of the site, whose plugin answers only for the token that it made, and answers 504 when no page answers within the bound.
    static async ask(scope, token, view, path) {
        const pages = await scope.clients.matchAll({ type: "window", includeUncontrolled: true });
        const answers = pages.filter((page) => page.frameType === "top-level").map((page) => HaylenWebViewWorker.post(page, { token, view, path }));
        const bound = new Promise((resolve) => setTimeout(() => resolve({ status: 504, type: "text/plain", bytes: null }), HaylenWebViewWorker.kWaitMilliseconds));
        const answer = await Promise.race([...answers, bound]);
        return new Response(answer.bytes, { status: answer.status, headers: { "Content-Type": answer.type || "application/octet-stream", "Cache-Control": "no-cache" } });
    }

    // Posts the request to one page with a channel of its own, whose answer settles the promise, while a page of another token never answers.
    static post(page, request) {
        return new Promise((resolve) => {
            const channel = new MessageChannel();
            channel.port1.onmessage = (event) => resolve(event.data);
            page.postMessage({ haylenWebView: "request", ...request }, [channel.port2]);
        });
    }
}

HaylenWebViewWorker.install(self);
