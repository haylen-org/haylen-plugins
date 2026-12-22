import Foundation

// The summary that the Lua of the phone sends with `watch.setSummaryAsync`, which the watch app writes into the app group of the parameter "appGroup".
struct WatchCompanionSummary: Decodable {
    let title: String
    let text: String
    let value: Double?
    let min: Double?
    let max: Double?

    static let file = "watch-companion-summary.json"
    static let groupKey = "WatchCompanionAppGroup"

    // The share of the range that the value fills, or nil for a summary without a value.
    var fraction: Double? {
        guard let value else {
            return nil
        }
        let low = min ?? 0
        let high = max ?? 1
        return (value - low) / (high - low)
    }

    // Reads the summary of the app group, or nil while the watch app wrote none.
    static func load() -> WatchCompanionSummary? {
        guard let group = Bundle.main.object(forInfoDictionaryKey: groupKey) as? String, let folder = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group) else {
            return nil
        }
        guard let data = try? Data(contentsOf: folder.appending(path: file)) else {
            return nil
        }
        return try? JSONDecoder().decode(WatchCompanionSummary.self, from: data)
    }
}
