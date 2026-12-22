import Foundation

// A screen that the Lua of the phone describes, a list of items, as the module `screens.lua` of the plugin checks it.
struct WatchCompanionScreen: Decodable, Identifiable {
    struct Item: Decodable, Identifiable {
        enum Kind: String, Decodable {
            case text
            case button
            case toggle
            case gauge
            case image
            case link
        }

        enum Style: String, Decodable {
            case title
            case body
            case caption
        }

        let kind: Kind
        let id: String
        let text: String?
        let style: Style?
        let title: String?
        let detail: String?
        let image: String?
        let description: String?
        let on: Bool?
        let value: Double?
        let min: Double?
        let max: Double?
        let screen: String?
    }

    let id: String
    let title: String?
    let items: [Item]
}
