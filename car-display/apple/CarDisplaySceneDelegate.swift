import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "apple.scene" contribution, so the runtime hands it every CarPlay scene. CarPlay hands a window only to a navigation app, whose map the app draws there.
@objc(CarDisplaySceneDelegate)
final class CarDisplaySceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController) {
        CarDisplayInterface.shared.connect(interfaceController, window: nil, style: templateApplicationScene.contentStyle)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController, to window: CPWindow) {
        CarDisplayInterface.shared.connect(interfaceController, window: window, style: templateApplicationScene.contentStyle)
    }

    // The car tells its day and night through the content style of the scene, which the map follows.
    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        CarDisplayInterface.shared.setContentStyle(contentStyle, of: .carplay)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnectInterfaceController interfaceController: CPInterfaceController) {
        CarDisplayInterface.shared.disconnect()
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnect interfaceController: CPInterfaceController, from window: CPWindow) {
        CarDisplayInterface.shared.disconnect()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        CarDisplayInterface.shared.setShowing(true, of: .carplay)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        CarDisplayInterface.shared.setShowing(false, of: .carplay)
    }
}
