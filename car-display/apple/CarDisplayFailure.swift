import Foundation

// A call that the native part refuses, which answers the promise of the Lua API with its sentence and code.
enum CarDisplayFailure: Error {
    case invalid(String)
    case unknownTemplate(String)
    case depth(Int)
    case nothingToShow(String)
    case unsupported(String)
    case refused(String)

    var message: String {
        switch self {
        case let .invalid(message), let .nothingToShow(message), let .unsupported(message):
            message
        case let .unknownTemplate(id):
            "The car shows no template of the id \"\(id)\". Show it with \"setRootAsync\" or \"pushAsync\" first."
        case let .depth(depth):
            "The car shows \(depth) templates already, the most that the category of the app allows. Pop one first."
        case let .refused(reason):
            "CarPlay did not take the change: \(reason)"
        }
    }

    var code: String {
        switch self {
        case .invalid:
            "invalidParams"
        case .unknownTemplate:
            "unknownTemplate"
        case .depth:
            "depth"
        case .nothingToShow:
            "nothingToShow"
        case .unsupported:
            "unsupported"
        case .refused:
            "failed"
        }
    }

    var payload: [String: Any] {
        ["message": message, "code": code]
    }
}
