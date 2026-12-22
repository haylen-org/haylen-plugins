import Foundation

// The settings of one web view, which the Lua module checked and hands the view in the parameters of its node: the page to open, the origins that the view opens, what happens to the others, the transparent background and the script that gives every page `window.haylen`.
struct WebViewSettings {
    // An origin that the view opens, with its subdomains when `subdomains` is true.
    struct Origin {
        let scheme: String
        let host: String
        let port: Int?
        let subdomains: Bool

        func matches(_ url: URL) -> Bool {
            guard let scheme = url.scheme?.lowercased(), let host = url.host?.lowercased(), scheme == self.scheme else {
                return false
            }
            let sameHost = host == self.host || (subdomains && host.hasSuffix("." + self.host))
            let defaultPort = scheme == "https" ? 443 : scheme == "http" ? 80 : nil
            return sameHost && (port == nil || (url.port ?? defaultPort) == port)
        }
    }

    // The page that the view opens: an address of the web, a file of the package or the text of a page with the package folder that its relative addresses start from.
    enum Page {
        case url(String)
        case file(String)
        case html(String, base: String)

        init(_ value: [String: Any]?) {
            if let file = value?["file"] as? String {
                self = .file(file)
            } else if let html = value?["html"] as? String {
                self = .html(html, base: value?["base"] as? String ?? "")
            } else {
                self = .url(value?["url"] as? String ?? "about:blank")
            }
        }
    }

    static let packageScheme = "haylen-webview"
    static let packageHost = "app"
    static let localSchemes: Set<String> = ["about", "data", "blob", packageScheme]

    let page: Page
    let allow: [Origin]?
    let opensExternal: Bool
    let transparent: Bool
    let script: String

    init(_ params: [String: Any]) {
        page = Page(params["page"] as? [String: Any])
        allow = (params["allow"] as? [[String: Any]])?.map { origin in
            Origin(scheme: origin["scheme"] as? String ?? "", host: origin["host"] as? String ?? "", port: origin["port"] as? Int, subdomains: origin["subdomains"] as? Bool ?? false)
        }
        opensExternal = params["external"] as? String != "block"
        transparent = params["transparent"] as? Bool ?? false
        script = params["script"] as? String ?? ""
    }

    // The address of a file of the package, which the scheme handler of the view serves.
    static func packageUrl(_ path: String) -> URL? {
        var components = URLComponents()
        components.scheme = packageScheme
        components.host = packageHost
        components.path = "/" + path
        return components.url
    }

    // Whether the view opens the address itself: the pages of the package and of the text of a page always, and the addresses of the web that `allow` holds, or every one without a list.
    func allows(_ url: URL) -> Bool {
        let scheme = url.scheme?.lowercased() ?? ""
        if Self.localSchemes.contains(scheme) {
            return true
        }
        guard let allow else {
            return scheme == "http" || scheme == "https"
        }
        return allow.contains { $0.matches(url) }
    }
}
