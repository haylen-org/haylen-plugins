import Foundation
import WebKit

// Serves the files of the package to the pages of one view under the scheme `haylen-webview`, which the Lua of the app reads, since the package of a release is encrypted and no page reads it directly. Each request reaches Lua as the event `fileRequested`, and the answer of `respond` completes it.
@MainActor
final class WebViewSchemeHandler: NSObject, WKURLSchemeHandler {
    private let request: HaylenViewRequest
    private var tasks: [Int: any WKURLSchemeTask] = [:]
    private var next = 0

    init(request: HaylenViewRequest) {
        self.request = request
    }

    func webView(_ webView: WKWebView, start task: any WKURLSchemeTask) {
        guard let url = task.request.url else {
            task.didFailWithError(URLError(.badURL))
            return
        }
        next += 1
        tasks[next] = task
        let path = url.path.hasPrefix("/") ? String(url.path.dropFirst()) : url.path
        request.send("fileRequested", data: ["request": next, "path": path])
    }

    func webView(_ webView: WKWebView, stop task: any WKURLSchemeTask) {
        tasks = tasks.filter { $0.value !== task }
    }

    // Completes a request with the answer of Lua: the bytes and the media type of the file, or a status without bytes.
    func respond(_ id: Int, status: Int, type: String?, bytes: Data?) {
        guard let task = tasks.removeValue(forKey: id), let url = task.request.url else {
            return
        }
        var headers = ["Cache-Control": "no-cache"]
        if let type {
            headers["Content-Type"] = type
        }
        let body = bytes ?? Data()
        headers["Content-Length"] = String(body.count)
        guard let response = HTTPURLResponse(url: url, statusCode: status, httpVersion: "HTTP/1.1", headerFields: headers) else {
            task.didFailWithError(URLError(.cannotParseResponse))
            return
        }
        task.didReceive(response)
        task.didReceive(body)
        task.didFinish()
    }

    // Ends every request that waits, once the view goes.
    func close() {
        for task in tasks.values {
            task.didFailWithError(URLError(.cancelled))
        }
        tasks.removeAll()
    }
}
