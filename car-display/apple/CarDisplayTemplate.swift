import CarPlay
import Foundation

// One description of a template that the app hands over, read once at the bridge, so a template that the car shows again after it connects builds without a failure.
struct CarDisplayTemplate {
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
    let tabs: [CarDisplayTemplate]

    // The map of CarPlay shows the buttons of the app over the map that the app draws, and no list, grid or information on it, which a template pushed over the map shows.
    init(_ description: [String: Any]) throws(CarDisplayFailure) {
        id = description["id"] as? String ?? ""
        guard let kind = Kind(rawValue: description["type"] as? String ?? "") else {
            throw CarDisplayFailure.invalid("The template \"\(id)\" has a type that CarPlay does not show.")
        }
        guard kind != .map || description["content"] == nil else {
            throw CarDisplayFailure.invalid("The map of CarPlay shows no content. Push the list, grid or information of the map \"\(id)\" over it with \"pushAsync\".")
        }

        if kind == .voiceControl {
            try Self.checkVoiceControl(description, id: id)
        }

        self.kind = kind
        fields = description
        var tabs: [CarDisplayTemplate] = []
        for tab in description["tabs"] as? [[String: Any]] ?? [] {
            tabs.append(try CarDisplayTemplate(tab))
        }
        self.tabs = tabs
    }

    // The voice control template shows the actions of the app from iOS 26.4 and the backgrounds of its states from iOS 27, in the number of buttons that CarPlay allows.
    private static func checkVoiceControl(_ description: [String: Any], id: String) throws(CarDisplayFailure) {
        let states = description["states"] as? [[String: Any]] ?? []
        let hasActions = description["actions"] != nil || states.contains { $0["actions"] != nil }
        if states.contains(where: { $0["background"] != nil }), #unavailable(iOS 27.0) {
            throw CarDisplayFailure.unsupported("The voice control template \"\(id)\" has a background, which CarPlay shows from iOS 27. Leave it out on older systems.")
        }
        guard #available(iOS 26.4, *) else {
            if hasActions {
                throw CarDisplayFailure.unsupported("The voice control template \"\(id)\" has actions, which CarPlay shows from iOS 26.4. Leave them out on older systems.")
            }
            return
        }

        let most = CPVoiceControlState.maximumActionButtonCount
        if let crowded = states.first(where: { ($0["actions"] as? [Any] ?? []).count > most }) {
            throw CarDisplayFailure.invalid("The state \"\(crowded["id"] as? String ?? "")\" of the voice control template \"\(id)\" has more actions than the \(most) that CarPlay shows.")
        }
    }
}
