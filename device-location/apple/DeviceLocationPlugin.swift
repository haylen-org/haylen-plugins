import CoreLocation
import Foundation

// Native part of the Device Location plugin on Apple platforms: one fix of Core Location or its updates, and the permissions `location`, `preciseLocation` and `backgroundLocation`. The runtime creates it by the class name that `plugin.json` gives, and loads it while the app launches.
@objc(DeviceLocationPlugin)
final class DeviceLocationPlugin: NSObject, HaylenPlugin {
    struct Empty: Codable {}

    struct Current: Decodable {
        let precise: Bool
        let timeout: Double
    }

    struct Watch: Decodable {
        let distance: Double
        let precise: Bool
        let background: Bool
    }

    private let authorization = LocationAuthorization()
    private var updates: LocationUpdates?

    // Counts the watches, the stops and the ends of apps, so a watch that awaits a permission learns that a later call took its place.
    private var request = 0

    func start(with context: HaylenPluginContext) {
        let updates = LocationUpdates(context: context)
        self.updates = updates

        for permission in authorization.permissions() {
            Permissions.add(permission, on: context)
        }

        // The updates end with the app that started them, while the plugin lives as long as the process.
        context.on("appStopping") { [unowned self] _ in
            self.request += 1
            updates.stop()
        }

        context.addHandler("current") { (params: Current) async throws -> LocationUpdates.Place in
            try await Permissions.require(params.precise ? "preciseLocation" : "location", on: context)
            try await Self.requireLocationOn()
            return try await updates.current(precise: params.precise, timeout: params.timeout)
        }

        context.addHandler("watch") { [unowned self] (params: Watch) async throws -> Empty? in
            self.request += 1
            let request = self.request
            try await Permissions.require(params.precise ? "preciseLocation" : "location", on: context)
            if params.background {
                try await Permissions.require("backgroundLocation", on: context)
            }
            try await Self.requireLocationOn()
            guard request == self.request else {
                throw HaylenFailure("The watch of the location stopped or started again before this one began.", code: "cancelled")
            }
            try updates.watch(distance: params.distance, precise: params.precise, background: params.background)
            return nil
        }

        context.addHandler("stop") { [unowned self] (_: Empty) async throws -> Empty? in
            self.request += 1
            updates.stop()
            return nil
        }
    }

    // Core Location reads whether the location of the device is on away from the main thread, since the answer may take a while.
    private static func requireLocationOn() async throws {
        let enabled = await Task.detached { CLLocationManager.locationServicesEnabled() }.value
        guard enabled else {
            throw HaylenFailure("The location of the device is turned off. The person turns it on in the settings of the system.", code: "locationOff")
        }
    }
}
