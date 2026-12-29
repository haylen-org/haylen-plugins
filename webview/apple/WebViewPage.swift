import Foundation
import WebKit
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// One web view that a `nativeView` node shows, a `WKWebView` with the script that gives every page `window.haylen`, the scheme handler of the files of the package and the decisions of the list of allowed origins. It reports the loading, the address, the title and the history of the page to the node, and opens the addresses that it refuses in the browser of the system when the view asks for it.
@MainActor
final class WebViewPage: NSObject, HaylenView, WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler {
    static let channel = "haylenWebView"

    let request: HaylenViewRequest
    private let web: WKWebView
    private let files: WebViewSchemeHandler
    private var settings: WebViewSettings
    private var observations: [NSKeyValueObservation] = []
    private let closed: (UInt64) -> Void

    // Makes the page of a node, or fails the node with the reason and returns nil.
    static func make(_ request: HaylenViewRequest, closed: @escaping (UInt64) -> Void) -> WebViewPage? {
        let settings = WebViewSettings(request.params)
        #if os(macOS)
        if settings.transparent {
            request.fail("A web view shows no transparent background on macOS, whose web view offers no public setting for it.")
            return nil
        }
        #endif
        return WebViewPage(request: request, settings: settings, closed: closed)
    }

    private init(request: HaylenViewRequest, settings: WebViewSettings, closed: @escaping (UInt64) -> Void) {
        self.request = request
        self.settings = settings
        self.closed = closed
        files = WebViewSchemeHandler(request: request)
        let configuration = WKWebViewConfiguration()
        configuration.setURLSchemeHandler(files, forURLScheme: WebViewSettings.packageScheme)
        configuration.userContentController.addUserScript(WKUserScript(source: settings.script, injectionTime: .atDocumentStart, forMainFrameOnly: true))
        web = WKWebView(frame: .zero, configuration: configuration)
        super.init()
        configuration.userContentController.add(self, name: Self.channel)
        web.navigationDelegate = self
        web.uiDelegate = self
        #if !os(macOS)
        if settings.transparent {
            web.isOpaque = false
            web.backgroundColor = .clear
            web.scrollView.backgroundColor = .clear
        }
        #endif
        observe()
        request.emit("attached", data: ["view": request.id])
        load(settings.page)
    }

    #if os(macOS)
    var view: NSView {
        web
    }
    #else
    var view: UIView {
        web
    }
    #endif

    func setParams(_ params: [String: Any]) {
        settings = WebViewSettings(params)
    }

    func releaseView() {
        observations.removeAll()
        web.configuration.userContentController.removeScriptMessageHandler(forName: Self.channel)
        web.stopLoading()
        files.close()
        closed(request.id)
    }

    func load(_ page: WebViewSettings.Page) {
        switch page {
        case .url(let address):
            guard let url = URL(string: address) else {
                request.emit("loadFailed", data: ["url": address, "code": "invalidAddress", "message": "The address \"\(address)\" is no address that a web view opens."])
                return
            }
            web.load(URLRequest(url: url))
        case .file(let path):
            guard let url = WebViewSettings.packageUrl(path) else {
                return
            }
            web.load(URLRequest(url: url))
        case .html(let html, let base):
            web.loadHTMLString(html, baseURL: WebViewSettings.packageUrl(base.isEmpty ? "" : base + "/"))
        }
    }

    func goBack() {
        web.goBack()
    }

    func goForward() {
        web.goForward()
    }

    func reload() {
        web.reload()
    }

    func stopLoading() {
        web.stopLoading()
    }

    // Delivers a JSON text to the `message` event of `window.haylen` in the page.
    func post(_ text: String) {
        web.evaluateJavaScript("window.haylen && window.haylen.deliver(\(Self.literal(text)))")
    }

    // Runs the wrapped script of `evaluateAsync`, which returns the JSON text of its value.
    func evaluate(_ script: String) async throws -> String {
        try await withCheckedThrowingContinuation { continuation in
            web.evaluateJavaScript(script) { value, error in
                if let error {
                    let message = (error as NSError).userInfo["WKJavaScriptExceptionMessage"] as? String ?? error.localizedDescription
                    continuation.resume(throwing: HaylenFailure("The script failed in the page: \(message)", code: "scriptFailed"))
                    return
                }
                continuation.resume(returning: value as? String ?? "null")
            }
        }
    }

    func respond(_ id: Int, status: Int, type: String?, bytes: Data?) {
        files.respond(id, status: status, type: type, bytes: bytes)
    }

    // A JavaScript string literal of a text, through the JSON writer, which escapes every character that a literal needs.
    static func literal(_ text: String) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: [text]), let array = String(data: data, encoding: .utf8) else {
            return "\"\""
        }
        return String(array.dropFirst().dropLast())
    }

    private func observe() {
        observations = [
            web.observe(\.url) { [weak self] web, _ in
                MainActor.assumeIsolated {
                    self?.request.emit("urlChanged", data: ["url": web.url?.absoluteString ?? ""])
                }
            },
            web.observe(\.title) { [weak self] web, _ in
                MainActor.assumeIsolated {
                    self?.request.emit("titleChanged", data: ["title": web.title ?? ""])
                }
            },
            web.observe(\.canGoBack) { [weak self] _, _ in
                MainActor.assumeIsolated {
                    self?.sendNavigation()
                }
            },
            web.observe(\.canGoForward) { [weak self] _, _ in
                MainActor.assumeIsolated {
                    self?.sendNavigation()
                }
            },
        ]
    }

    private func sendNavigation() {
        request.emit("navigation", data: ["canGoBack": web.canGoBack, "canGoForward": web.canGoForward])
    }

    // Refuses an address outside the list and opens it in the browser of the system when the view asks for it.
    private func block(_ url: URL) {
        let opened = settings.opensExternal
        if opened {
            #if os(macOS)
            NSWorkspace.shared.open(url)
            #else
            UIApplication.shared.open(url)
            #endif
        }
        request.emit("urlBlocked", data: ["url": url.absoluteString, "opened": opened])
    }

    func webView(_ webView: WKWebView, decidePolicyFor action: WKNavigationAction, decisionHandler: @escaping @MainActor (WKNavigationActionPolicy) -> Void) {
        guard let url = action.request.url, action.targetFrame?.isMainFrame ?? true else {
            decisionHandler(.allow)
            return
        }
        if settings.allows(url) {
            decisionHandler(.allow)
            return
        }
        decisionHandler(.cancel)
        block(url)
    }

    // A link that opens a new window opens in this view when the list allows it, since the view has no windows of its own.
    func webView(_ webView: WKWebView, createWebViewWith configuration: WKWebViewConfiguration, for action: WKNavigationAction, windowFeatures: WKWindowFeatures) -> WKWebView? {
        guard let url = action.request.url else {
            return nil
        }
        if settings.allows(url) {
            webView.load(action.request)
        } else {
            block(url)
        }
        return nil
    }

    func webView(_ webView: WKWebView, didStartProvisionalNavigation navigation: WKNavigation!) {
        request.emit("loadStarted", data: ["url": webView.url?.absoluteString ?? ""])
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        request.emit("loaded", data: ["url": webView.url?.absoluteString ?? ""])
    }

    func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: any Error) {
        fail(webView, error)
    }

    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: any Error) {
        fail(webView, error)
    }

    private func fail(_ webView: WKWebView, _ error: any Error) {
        let failure = error as NSError
        let code = failure.domain == NSURLErrorDomain && failure.code == NSURLErrorCancelled ? "cancelled" : "loadFailed"
        let url = failure.userInfo[NSURLErrorFailingURLStringErrorKey] as? String ?? webView.url?.absoluteString ?? ""
        request.emit("loadFailed", data: ["url": url, "code": code, "message": failure.localizedDescription])
    }

    // Takes the messages of the main frame of a page that the list allows, so a frame of another site inside the page sends nothing to the app.
    func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame, let text = message.body as? String, let url = web.url, settings.allows(url) else {
            return
        }
        request.emit("message", data: ["text": text, "url": url.absoluteString])
    }
}
