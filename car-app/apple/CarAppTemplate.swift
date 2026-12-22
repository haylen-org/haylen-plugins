import Foundation

// One description of a template that the app hands over, read once at the bridge, so a template that the car shows again after it connects builds without a failure.
struct CarAppTemplate {
    enum Kind: String {
        case list
        case grid
        case tabs
        case information
        case pointsOfInterest
        case map
        case search
        case voiceControl
        case alert
        case actionSheet
        case nowPlaying
    }

    let id: String
    let kind: Kind
    let fields: [String: Any]
    let tabs: [CarAppTemplate]

    // The map of CarPlay shows the buttons of the app over the map that the app draws, and no list, grid or information on it, which a template pushed over the map shows.
    init(_ description: [String: Any]) throws(CarAppFailure) {
        id = description["id"] as? String ?? ""
        guard let kind = Kind(rawValue: description["type"] as? String ?? "") else {
            throw CarAppFailure.invalid("The template \"\(id)\" has a type that CarPlay does not show.")
        }
        guard kind != .map || description["content"] == nil else {
            throw CarAppFailure.invalid("The map of CarPlay shows no content. Push the list, grid or information of the map \"\(id)\" over it with \"pushAsync\".")
        }

        self.kind = kind
        fields = description
        var tabs: [CarAppTemplate] = []
        for tab in description["tabs"] as? [[String: Any]] ?? [] {
            tabs.append(try CarAppTemplate(tab))
        }
        self.tabs = tabs
    }
}
