import CarPlay
import UIKit

// The car display of CarPlay for the Car Display plugin: the stack of the descriptions that the app shows, the templates of CarPlay built from them while a car shows the app, the events of those templates, the map of a navigation app as a display of the engine, and what the car limits. Everything runs on the main thread.
@MainActor
final class CarDisplayInterface: NSObject, CPInterfaceControllerDelegate, CPSessionConfigurationDelegate {
    static let shared = CarDisplayInterface()

    // The step that one press of the arrows of the panning interface or of the knob moves the map, in points.
    static let knobStep: CGFloat = 60

    // The descriptions of the templates that the car shows, the root first, and the one that shows over them, which outlive the car display.
    private(set) var stack: [CarDisplayTemplate] = []
    private(set) var presented: CarDisplayTemplate?

    // The templates of CarPlay built from the stack while a car shows the app, in the same order.
    var built: [CPTemplate] = []
    var builtPresented: CPTemplate?

    // The answers that the searches of the person wait for, by the id of their search template.
    var searches: [String: ([CPListItem]) -> Void] = [:]

    let dashboard = CarDisplayDashboard()
    private var controller: CPInterfaceController?
    private var session: CPSessionConfiguration?
    private var hold: HaylenEngineHold?
    var maps: [CarDisplayMapController.Surface: CarDisplayMapController] = [:]
    private var panned = CGPoint.zero

    var context: HaylenPluginContext? {
        CarDisplayPlugin.context
    }

    var connection: [String: Any] {
        ["connection": controller == nil ? "none" : "projection"]
    }

    // The scale of the car display, which the images of the templates take, and 1 while no car shows the app.
    var scale: CGFloat {
        controller?.carTraitCollection.displayScale ?? 1
    }

    var report: [String: Any] {
        ["connection": connection["connection"] ?? "none", "drivingState": "unknown", "limits": limits]
    }

    private var limits: [String: Any] {
        var limits: [String: Any] = ["listItems": CPListTemplate.maximumItemCount, "gridItems": CPGridTemplateMaximumItems, "scale": scale]
        if let session {
            limits["keyboard"] = session.limitedUserInterfaces.contains(.keyboard)
            limits["lists"] = session.limitedUserInterfaces.contains(.lists)
        }
        return limits
    }

    func emit(_ event: String, _ payload: [String: Any]) {
        context?.emit(event, payload: payload, options: [])
    }

    // The car display connects: the app runs while it shows, with or without a window, and the templates of the app show at once.
    func connect(_ interfaceController: CPInterfaceController, window: CPWindow?, style: UIUserInterfaceStyle) {
        controller = interfaceController
        interfaceController.delegate = self
        session = CPSessionConfiguration(delegate: self)
        hold = context?.holdEngine("car")
        if let window {
            showMap(on: .carplay, in: window, style: style)
        }
        showStack()
        emit("connectionChanged", report)
    }

    func disconnect() {
        removeMap(of: .carplay)
        controller = nil
        session = nil
        built = []
        builtPresented = nil
        answerSearches()
        hold?.release()
        hold = nil
        emit("connectionChanged", report)
    }

    func setRoot(_ template: CarDisplayTemplate) {
        stack = [template]
        presented = nil
        guard let controller else {
            return
        }

        let root = build(template)
        built = [root]
        builtPresented = nil
        controller.setRootTemplate(root, animated: true, completion: nil)
    }

    func push(_ template: CarDisplayTemplate, depth: Int) throws(CarDisplayFailure) {
        guard !stack.isEmpty else {
            throw CarDisplayFailure.nothingToShow("The car shows no root template yet. Show one with \"setRootAsync\" first.")
        }
        guard stack.count < depth else {
            throw CarDisplayFailure.depth(stack.count)
        }

        stack.append(template)
        guard let controller else {
            return
        }

        let pushed = build(template)
        built.append(pushed)
        controller.pushTemplate(pushed, animated: true, completion: nil)
    }

    func pop() throws(CarDisplayFailure) {
        guard stack.count > 1 else {
            throw CarDisplayFailure.nothingToShow("The car shows the root template alone, which stays.")
        }

        stack.removeLast()
        guard let controller else {
            return
        }

        built.removeLast()
        controller.popTemplate(animated: true, completion: nil)
    }

    func popToRoot() throws(CarDisplayFailure) {
        guard !stack.isEmpty else {
            throw CarDisplayFailure.nothingToShow("The car shows no root template yet. Show one with \"setRootAsync\" first.")
        }

        stack.removeSubrange(1...)
        guard let controller else {
            return
        }

        built.removeSubrange(1...)
        controller.popToRootTemplate(animated: true, completion: nil)
    }

    // Shows a template over every other, in place of the one that shows there.
    func show(_ template: CarDisplayTemplate) {
        let replaced = builtPresented != nil
        presented = template
        guard let controller else {
            return
        }

        let shown = build(template)
        builtPresented = shown
        if replaced {
            controller.dismissTemplate(animated: false, completion: nil)
        }
        controller.presentTemplate(shown, animated: true, completion: nil)
    }

    func dismiss() throws(CarDisplayFailure) {
        guard presented != nil else {
            throw CarDisplayFailure.nothingToShow("The car shows no template over the others.")
        }

        takePresentedAway()
    }

    func takePresentedAway() {
        presented = nil
        builtPresented = nil
        controller?.dismissTemplate(animated: true, completion: nil)
    }

    // Changes the template of the same id in place, in the stack, inside its tabs or over the others.
    func update(_ template: CarDisplayTemplate) throws(CarDisplayFailure) {
        if let index = stack.firstIndex(where: { $0.id == template.id }) {
            stack[index] = template
            if index < built.count {
                refresh(built[index], with: template)
            }
            return
        }
        if presented?.id == template.id {
            presented = template
            if let builtPresented {
                refresh(builtPresented, with: template)
            }
            return
        }
        for (index, root) in stack.enumerated() where root.tabs.contains(where: { $0.id == template.id }) {
            var fields = root.fields
            let tabs = root.tabs.map { $0.id == template.id ? template.fields : $0.fields }
            fields["tabs"] = tabs
            let changed = try CarDisplayTemplate(fields)
            stack[index] = changed
            if index < built.count {
                refresh(built[index], with: changed)
            }
            return
        }
        throw CarDisplayFailure.unknownTemplate(template.id)
    }

    // Builds every template of the stack for a car display that connected, the root first, and the one that shows over them.
    private func showStack() {
        guard let controller, !stack.isEmpty else {
            return
        }

        built = stack.map(build)
        controller.setRootTemplate(built[0], animated: false, completion: nil)
        for template in built.dropFirst() {
            controller.pushTemplate(template, animated: false, completion: nil)
        }
        if let presented {
            let shown = build(presented)
            builtPresented = shown
            controller.presentTemplate(shown, animated: false, completion: nil)
        }
    }

    // The searches that wait for results end with none once the car display goes away.
    private func answerSearches() {
        let waiting = searches
        searches = [:]
        for answer in waiting.values {
            answer([])
        }
    }

    func connectDashboard(_ dashboardController: CPDashboardController, window: UIWindow, scene: CPTemplateApplicationDashboardScene) {
        showMap(on: .dashboard, in: window, style: nil)
        dashboard.connect(dashboardController, scene: scene)
    }

    func disconnectDashboard() {
        removeMap(of: .dashboard)
        dashboard.disconnect()
    }

    func showMap(on surface: CarDisplayMapController.Surface, in window: UIWindow, style: UIUserInterfaceStyle?) {
        let map = CarDisplayMapController(context: context, surface: surface, style: style)
        maps[surface]?.remove()
        maps[surface] = map
        window.rootViewController = map
    }

    func removeMap(of surface: CarDisplayMapController.Surface) {
        maps[surface]?.remove()
        maps[surface] = nil
    }

    func setShowing(_ showing: Bool, of surface: CarDisplayMapController.Surface) {
        maps[surface]?.isShowing = showing
    }

    func setContentStyle(_ style: UIUserInterfaceStyle, of surface: CarDisplayMapController.Surface) {
        maps[surface]?.style = style
    }

    func zoomCluster(_ direction: String) {
        emit("zoom", ["display": "car-display.cluster", "direction": direction])
    }

    // The person went back with the button of the car, which takes the templates over the one that appears away.
    nonisolated func templateDidAppear(_ aTemplate: CPTemplate, animated: Bool) {
        MainActor.assumeIsolated {
            guard let controller, controller.templates.count < built.count else {
                return
            }

            while built.count > controller.templates.count {
                built.removeLast()
                let template = stack.removeLast()
                emit("popped", ["template": template.id])
            }
        }
    }

    nonisolated func templateDidDisappear(_ aTemplate: CPTemplate, animated: Bool) {
        MainActor.assumeIsolated {
            guard let builtPresented, aTemplate === builtPresented else {
                return
            }

            let id = presented?.id ?? ""
            self.builtPresented = nil
            presented = nil
            emit("popped", ["template": id])
        }
    }

    nonisolated func sessionConfiguration(_ sessionConfiguration: CPSessionConfiguration, limitedUserInterfacesChanged limitedUserInterfaces: CPLimitableUserInterface) {
        MainActor.assumeIsolated {
            emit("limitsChanged", report)
        }
    }

    // A pan of the map reaches the app as the scroll of the car display, in the points that the finger moved since the last update.
    func beginPan() {
        panned = .zero
        maps[.carplay]?.postPan(.zero, phase: .began)
    }

    func updatePan(_ translation: CGPoint) {
        let step = CGPoint(x: translation.x - panned.x, y: translation.y - panned.y)
        panned = translation
        maps[.carplay]?.postPan(step, phase: .changed)
    }

    func endPan() {
        maps[.carplay]?.postPan(.zero, phase: .ended)
    }

    // The arrows of the panning interface and the knob move the map by a step, as a short pan does.
    func pan(_ direction: CPMapTemplate.PanDirection) {
        var step = CGPoint.zero
        if direction.contains(.left) {
            step.x += Self.knobStep
        }
        if direction.contains(.right) {
            step.x -= Self.knobStep
        }
        if direction.contains(.up) {
            step.y += Self.knobStep
        }
        if direction.contains(.down) {
            step.y -= Self.knobStep
        }
        maps[.carplay]?.postPan(step, phase: .none)
    }
}
