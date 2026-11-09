import Foundation

// One item of the queue as the Lua API sends it: a remote address or the absolute path of a file of the app, with what the controls of the system show of it. An item that the mixer plays names neither, since the controls only show it.
struct AudioPlayerItem: Sendable {
    let id: String?
    let title: String
    let artist: String
    let album: String
    let duration: Double
    let artwork: Data?
    let artworkURL: URL?
    let url: URL?

    init?(_ value: Any) {
        guard let fields = value as? [String: Any] else {
            return nil
        }
        if let address = fields["url"] as? String {
            url = URL(string: address)
        } else {
            url = (fields["file"] as? String).map { URL(fileURLWithPath: $0) }
        }
        id = fields["id"] as? String
        title = fields["title"] as? String ?? ""
        artist = fields["artist"] as? String ?? ""
        album = fields["album"] as? String ?? ""
        duration = (fields["duration"] as? NSNumber)?.doubleValue ?? 0
        artwork = fields["artwork"] as? Data
        artworkURL = (fields["artworkUrl"] as? String).flatMap(URL.init(string:))
    }

    static func list(_ value: Any?) -> [AudioPlayerItem]? {
        guard let entries = value as? [Any] else {
            return nil
        }
        let items = entries.compactMap(AudioPlayerItem.init)
        return items.count == entries.count && items.allSatisfy({ $0.url != nil }) ? items : nil
    }

    // The item as the Lua API reads it back, such as when the app attaches to the queue that played before it started.
    var fields: [String: Any] {
        var fields: [String: Any] = ["title": title, "artist": artist, "album": album, "duration": duration]
        fields["id"] = id
        if let url, url.isFileURL {
            fields["file"] = url.path
        } else {
            fields["url"] = url?.absoluteString
        }
        return fields
    }
}
