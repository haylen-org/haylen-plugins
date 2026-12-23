import Foundation

// A call that the native part refuses, which answers the promise of the Lua API with its sentence and code.
enum CarDisplayFailure: Error {
    case invalid(String)
    case unknownTemplate(String)
    case depth(Int)
    case nothingToShow(String)
    case unsupported(String)

    var payload: [String: Any] {
        switch self {
        case let .invalid(message):
            ["message": message, "code": "invalidParams"]
        case let .unknownTemplate(id):
            ["message": "The car shows no template of the id \"\(id)\". Show it with \"setRootAsync\" or \"pushAsync\" first.", "code": "unknownTemplate"]
        case let .depth(depth):
            ["message": "The car shows \(depth) templates already, the most that the category of the app allows. Pop one first.", "code": "depth"]
        case let .nothingToShow(message):
            ["message": message, "code": "nothingToShow"]
        case let .unsupported(message):
            ["message": message, "code": "unsupported"]
        }
    }
}
