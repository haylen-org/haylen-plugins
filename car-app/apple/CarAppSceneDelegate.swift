import CarPlay
import UIKit

// The delegate of the scene of the car display, which the plugin declares with its "apple.scene" contribution, so the runtime hands it every CarPlay scene. CarPlay hands a window only to a navigation app, whose map the app draws there.
@objc(CarAppSceneDelegate)
final class CarAppSceneDelegate: UIResponder, CPTemplateApplicationSceneDelegate {
    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController) {
        CarAppInterface.shared.connect(interfaceController, window: nil, style: templateApplicationScene.contentStyle)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didConnect interfaceController: CPInterfaceController, to window: CPWindow) {
        CarAppInterface.shared.connect(interfaceController, window: window, style: templateApplicationScene.contentStyle)
    }

    // The car tells its day and night through the content style of the scene, which the map follows.
    func contentStyleDidChange(_ contentStyle: UIUserInterfaceStyle) {
        CarAppInterface.shared.setContentStyle(contentStyle, of: .carplay)
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnectInterfaceController interfaceController: CPInterfaceController) {
        CarAppInterface.shared.disconnect()
    }

    func templateApplicationScene(_ templateApplicationScene: CPTemplateApplicationScene, didDisconnect interfaceController: CPInterfaceController, from window: CPWindow) {
        CarAppInterface.shared.disconnect()
    }

    func sceneWillEnterForeground(_ scene: UIScene) {
        CarAppInterface.shared.setShowing(true, of: .carplay)
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        CarAppInterface.shared.setShowing(false, of: .carplay)
    }
}
