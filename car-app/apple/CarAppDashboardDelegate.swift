import CarPlay
import UIKit

// The delegate of the scene of the Dashboard of CarPlay, which the plugin declares with its "apple.scene" contribution and the key "CPSupportsDashboardNavigationScene" of the scene manifest when the parameter "navigationScenes" is on, so CarPlay shows the map of a navigation app in its Dashboard, under the maneuvers of the guidance, which CarPlay draws itself, or beside the shortcuts of the app while no guidance drives. The Dashboard takes no touch.
@objc(CarAppDashboardDelegate)
final class CarAppDashboardDelegate: UIResponder, CPTemplateApplicationDashboardSceneDelegate {
    func templateApplicationDashboardScene(_ templateApplicationDashboardScene: CPTemplateApplicationDashboardScene, didConnect dashboardController: CPDashboardController, to window: UIWindow) {
        CarAppInterface.shared.connectDashboard(dashboardController, window: window, scene: templateApplicationDashboardScene)
    }

    func templateApplicationDashboardScene(_ templateApplicationDashboardScene: CPTemplateApplicationDashboardScene, didDisconnect dashboardController: CPDashboardController, from window: UIWindow) {
        CarAppInterface.shared.disconnectDashboard()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        CarAppInterface.shared.setShowing(true, of: .dashboard)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        CarAppInterface.shared.setShowing(false, of: .dashboard)
    }
}
