import Foundation
import WebKit

// The native part of the plugin on iOS, iPadOS, Mac Catalyst, visionOS and macOS. It adds the view `page`, a `WKWebView` for every `nativeView` node that names it, and answers the calls of the Lua module for the view that each call names in `view`. Apple TV has no web view, so tvOS takes no native part.
@objc(WebViewPlugin)
final class WebViewPlugin: NSObject, HaylenPlugin {
    struct Target: Decodable {
        let view: UInt64
    }

    struct Load: Decodable {
        let view: UInt64
        let page: Page
    }

    struct Page: Decodable {
        let url: String?
        let file: String?
        let html: String?
        let base: String?
    }

    struct Post: Decodable {
        let view: UInt64
        let text: String
    }

    struct Evaluate: Decodable {
        let view: UInt64
        let script: String
    }

    struct Evaluated: Encodable {
        let result: String
    }

    struct Clear: Decodable {
        let cookies: Bool
        let cache: Bool
        let storage: Bool
    }

    private var context: HaylenPluginContext!
    private var pages: [UInt64: WebViewPage] = [:]
    private var connection: HaylenConnection?

    func start(with context: HaylenPluginContext) {
        self.context = context
        connection = context.views.add("page") { [unowned self] request in
            let page = WebViewPage.make(request) { [unowned self] id in
                self.pages[id] = nil
            }
            self.pages[request.id] = page
            return page
        }
        context.addHandler("load") { [unowned self] (load: Load) async throws -> Bool in
            let page = try self.page(load.view)
            if let file = load.page.file {
                page.load(.file(file))
            } else if let html = load.page.html {
                page.load(.html(html, base: load.page.base ?? ""))
            } else {
                page.load(.url(load.page.url ?? "about:blank"))
            }
            return true
        }
        context.addHandler("back") { [unowned self] (target: Target) async throws -> Bool in
            try self.page(target.view).goBack()
            return true
        }
        context.addHandler("forward") { [unowned self] (target: Target) async throws -> Bool in
            try self.page(target.view).goForward()
            return true
        }
        context.addHandler("reload") { [unowned self] (target: Target) async throws -> Bool in
            try self.page(target.view).reload()
            return true
        }
        context.addHandler("stopLoading") { [unowned self] (target: Target) async throws -> Bool in
            try self.page(target.view).stopLoading()
            return true
        }
        context.addHandler("post") { [unowned self] (post: Post) async throws -> Bool in
            try self.page(post.view).post(post.text)
            return true
        }
        context.addHandler("evaluate") { [unowned self] (evaluate: Evaluate) async throws -> Evaluated in
            Evaluated(result: try await self.page(evaluate.view).evaluate(evaluate.script))
        }
        context.addHandler("respond") { [unowned self] params, reply in
            let payload = params as? [String: Any] ?? [:]
            let view = (payload["view"] as? NSNumber)?.uint64Value ?? 0
            let request = (payload["request"] as? NSNumber)?.intValue ?? 0
            let status = (payload["status"] as? NSNumber)?.intValue ?? 404
            self.pages[view]?.respond(request, status: status, type: payload["type"] as? String, bytes: payload["bytes"] as? Data)
            reply(true, true)
            return nil
        }
        context.addHandler("clearData") { (clear: Clear) async throws -> Bool in
            await WebViewPlugin.clear(clear)
            return true
        }
    }

    // The page of a view that a call names, which a node that left its GUI no longer has.
    private func page(_ view: UInt64) throws -> WebViewPage {
        guard let page = pages[view] else {
            throw HaylenFailure("The web view \(view) shows no page, since its node left its GUI.", code: "unavailable")
        }
        return page
    }

    @MainActor
    private static func clear(_ clear: Clear) async {
        var types: Set<String> = []
        if clear.cookies {
            types.insert(WKWebsiteDataTypeCookies)
        }
        if clear.cache {
            types.formUnion([WKWebsiteDataTypeDiskCache, WKWebsiteDataTypeMemoryCache, WKWebsiteDataTypeFetchCache])
        }
        if clear.storage {
            types.formUnion([WKWebsiteDataTypeLocalStorage, WKWebsiteDataTypeSessionStorage, WKWebsiteDataTypeIndexedDBDatabases, WKWebsiteDataTypeServiceWorkerRegistrations])
        }
        await WKWebsiteDataStore.default().removeData(ofTypes: types, modifiedSince: .distantPast)
    }
}
