import Foundation

// A call that the native part refuses, which answers the promise of the Lua API with its sentence and code.
enum AudioPlayerFailure: Error {
    case invalid(String)

    var payload: [String: Any] {
        switch self {
        case let .invalid(message):
            ["message": message, "code": "invalidParams"]
        }
    }
}
