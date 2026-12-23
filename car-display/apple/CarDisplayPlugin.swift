import Foundation

// Native part of the Car Display plugin on iOS, where the car display of CarPlay shows the templates that the app describes. The interface keeps those descriptions for the process, so the scene of a car that connects later, or again, shows them at once.
@objc(CarDisplayPlugin)
final class CarDisplayPlugin: NSObject, HaylenPlugin {
    // The context of the plugin, which the delegates of the scenes of CarPlay reach, since UIKit creates them after the plugin class loads.
    private(set) static var context: HaylenPluginContext?

    func start(with context: HaylenPluginContext) {
        Self.context = context
        let interface = CarDisplayInterface.shared

        add(context, "attach") { _ in interface.report }
        add(context, "setRoot") { params throws(CarDisplayFailure) in
            interface.setRoot(try Self.template(params))
            return interface.connection
        }
        add(context, "push") { params throws(CarDisplayFailure) in
            try interface.push(Self.template(params), depth: Self.depth(params))
            return interface.connection
        }
        add(context, "update") { params throws(CarDisplayFailure) in
            try interface.update(Self.template(params))
            return interface.connection
        }
        add(context, "pop") { _ throws(CarDisplayFailure) in
            try interface.pop()
            return interface.connection
        }
        add(context, "popToRoot") { _ throws(CarDisplayFailure) in
            try interface.popToRoot()
            return interface.connection
        }
        add(context, "present") { params throws(CarDisplayFailure) in
            interface.show(try Self.template(params))
            return interface.connection
        }
        add(context, "dismiss") { _ throws(CarDisplayFailure) in
            try interface.dismiss()
            return interface.connection
        }
        add(context, "setDashboard") { params throws(CarDisplayFailure) in
            try interface.dashboard.set(buttons: params["buttons"] as? [[String: Any]] ?? [], clusterText: params["clusterText"] as? [String] ?? [])
            return interface.connection
        }
    }

    private func add(_ context: HaylenPluginContext, _ method: String, _ handle: @escaping @MainActor ([String: Any]) throws(CarDisplayFailure) -> [String: Any]) {
        context.addHandler(method) { params, reply in
            do throws(CarDisplayFailure) {
                reply(true, try handle(params as? [String: Any] ?? [:]))
            } catch {
                reply(false, error.payload)
            }
            return nil
        }
    }

    private static func template(_ params: [String: Any]) throws(CarDisplayFailure) -> CarDisplayTemplate {
        guard let template = params["template"] as? [String: Any] else {
            throw CarDisplayFailure.invalid("The call names no template.")
        }
        return try CarDisplayTemplate(template)
    }

    private static func depth(_ params: [String: Any]) -> Int {
        (params["depth"] as? NSNumber)?.intValue ?? 5
    }
}
