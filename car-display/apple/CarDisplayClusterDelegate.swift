import CarPlay
import UIKit

// The delegate of the scene of the instrument cluster of CarPlay, which the plugin declares with its "apple.scene" contribution and the key "CPSupportsInstrumentClusterNavigationScene" of the scene manifest when the parameter "navigationScenes" is on, so a car whose cluster shows maps shows the map of the app there, under the maneuvers of the guidance, which CarPlay draws itself. The cluster hands its window to the delegate of its controller once the car shows it, and its zoom comes from the controls of the car.
@objc(CarDisplayClusterDelegate)
final class CarDisplayClusterDelegate: UIResponder, CPTemplateApplicationInstrumentClusterSceneDelegate, CPInstrumentClusterControllerDelegate {
    private var style = UIUserInterfaceStyle.unspecified

    func templateApplicationInstrumentClusterScene(_ templateApplicationInstrumentClusterScene: CPTemplateApplicationInstrumentClusterScene, didConnect instrumentClusterController: CPInstrumentClusterController) {
        style = templateApplicationInstrumentClusterScene.contentStyle
        CarDisplayInterface.shared.dashboard.connectCluster(instrumentClusterController)
        instrumentClusterController.delegate = self
    }

    func templateApplicationInstrumentClusterScene(_ templateApplicationInstrumentClusterScene: CPTemplateApplicationInstrumentClusterScene, didDisconnectInstrumentClusterController instrumentClusterController: CPInstrumentClusterController) {
        CarDisplayInterface.shared.dashboard.disconnectCluster()
        CarDisplayInterface.shared.removeMap(of: .cluster)
    }

    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        style = contentStyle
        CarDisplayInterface.shared.setContentStyle(contentStyle, of: .cluster)
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        CarDisplayInterface.shared.setShowing(true, of: .cluster)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        CarDisplayInterface.shared.setShowing(false, of: .cluster)
    }

    // CarPlay calls the delegate of the controller on the main thread, although the protocol names no actor.
    nonisolated func instrumentClusterControllerDidConnect(_ instrumentClusterWindow: UIWindow) {
        MainActor.assumeIsolated {
            CarDisplayInterface.shared.showMap(on: .cluster, in: instrumentClusterWindow, style: style)
        }
    }

    nonisolated func instrumentClusterControllerDidDisconnectWindow(_ instrumentClusterWindow: UIWindow) {
        MainActor.assumeIsolated {
            CarDisplayInterface.shared.removeMap(of: .cluster)
        }
    }

    nonisolated func instrumentClusterControllerDidZoom(in instrumentClusterController: CPInstrumentClusterController) {
        MainActor.assumeIsolated {
            CarDisplayInterface.shared.zoomCluster("in")
        }
    }

    nonisolated func instrumentClusterControllerDidZoomOut(_ instrumentClusterController: CPInstrumentClusterController) {
        MainActor.assumeIsolated {
            CarDisplayInterface.shared.zoomCluster("out")
        }
    }
}
