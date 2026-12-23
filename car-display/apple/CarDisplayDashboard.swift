import CarPlay
import UIKit

// The Dashboard and the instrument cluster of CarPlay, which show the map of a navigation app beside the car display. CarPlay shows the map in the Dashboard only while the app guides or offers shortcuts there, so the app hands its shortcuts with "setDashboardAsync", and the cluster shows the texts of the app while no guidance drives. The process of CarPlay that draws the templates ends on an empty list of shortcuts, so the Dashboard keeps the last shortcuts that the app handed over.
@MainActor
final class CarDisplayDashboard {
    // CarPlay shows at most two shortcuts in the Dashboard.
    static let shortcutCount = 2

    private(set) var buttons: [[String: Any]] = []
    private(set) var clusterText: [String] = []
    private var controller: CPDashboardController?
    private var scene: CPTemplateApplicationDashboardScene?
    private var cluster: CPInstrumentClusterController?

    func set(buttons: [[String: Any]], clusterText: [String]) throws(CarDisplayFailure) {
        guard buttons.count <= Self.shortcutCount else {
            throw CarDisplayFailure.invalid("The Dashboard of CarPlay shows at most \(Self.shortcutCount) buttons.")
        }

        self.clusterText = clusterText
        cluster?.inactiveDescriptionVariants = clusterText
        guard !buttons.isEmpty else {
            return
        }

        self.buttons = buttons
        showButtons()
    }

    func connect(_ dashboardController: CPDashboardController, scene dashboardScene: CPTemplateApplicationDashboardScene) {
        controller = dashboardController
        scene = dashboardScene
        showButtons()
    }

    func disconnect() {
        controller = nil
        scene = nil
    }

    func connectCluster(_ clusterController: CPInstrumentClusterController) {
        cluster = clusterController
        clusterController.inactiveDescriptionVariants = clusterText
    }

    func disconnectCluster() {
        cluster = nil
    }

    private func showButtons() {
        guard let controller, !buttons.isEmpty else {
            return
        }

        controller.shortcutButtons = buttons.map { button in
            let id = button["id"] as? String ?? ""
            let titles = button["titles"] as? [String] ?? []
            let subtitles = button["subtitles"] as? [String] ?? []
            let image = CarDisplayInterface.shared.image(button["image"]) ?? UIImage()
            let link = button["link"] as? String
            return CPDashboardButton(titleVariants: titles, subtitleVariants: subtitles, image: image) { [weak self] _ in
                self?.press(id, link: link)
            }
        }
    }

    // A shortcut runs while CarPlay keeps showing its Dashboard. Its link, which must be one that the app declares, opens the app on the car display, which CarPlay answers by bringing the app there.
    private func press(_ id: String, link: String?) {
        CarDisplayInterface.shared.emit("action", ["template": "dashboard", "action": id])
        guard let link, let url = URL(string: link), let scene else {
            return
        }

        scene.open(url, options: nil) { opened in
            guard !opened else {
                return
            }

            Task { @MainActor in
                CarDisplayInterface.shared.emit("action", ["template": "dashboard", "action": id, "opened": false])
            }
        }
    }
}
