import UIKit

// The view of one scene of CarPlay that the app draws into, the base view of the car display of a navigation app, the Dashboard or the instrument cluster, which the plugin hands the engine as a display of its own, such as `car-display.dashboard`, so the app draws its map over the whole view. The safe area of the view follows what CarPlay draws over it, such as the panels and buttons of the car display, so the part that nothing covers becomes the work area of the display, and the day and night of the car become its appearance. From the moment its scene connects until the plugin removes it, it holds the engine, so the app runs and draws there also when CarPlay starts it without the phone.
@MainActor
final class CarDisplayMapController: UIViewController {
    // The scenes of CarPlay that show the map, each named as the display that it adds, with the title that people read.
    enum Surface: String {
        case carplay
        case dashboard
        case cluster

        var title: String {
            switch self {
            case .carplay:
                "CarPlay"
            case .dashboard:
                "CarPlay Dashboard"
            case .cluster:
                "Instrument cluster"
            }
        }
    }

    private static let waitingColor = UIColor(red: 0.055, green: 0.078, blue: 0.188, alpha: 1)

    private let surface: Surface
    private let context: HaylenPluginContext?
    private let hold: HaylenEngineHold?
    private var display: HaylenDisplay?

    // The content style that the scene tells, the day and night of the car, or nil for the Dashboard, whose scene tells none, so its map takes the style of its window, which it reads at every layout and from iOS 17 at every change.
    var style: UIUserInterfaceStyle? {
        didSet {
            follow()
        }
    }

    init(context: HaylenPluginContext?, surface: Surface, style: UIUserInterfaceStyle?) {
        self.context = context
        self.surface = surface
        self.style = style
        hold = context?.holdEngine("car")
        super.init(nibName: nil, bundle: nil)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) {
        nil
    }

    // The color shows only until the first frame of the app reaches the display.
    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = Self.waitingColor
        display = context?.addDisplay(surface.rawValue, title: surface.title, view: view)
        if #available(iOS 17.0, *) {
            registerForTraitChanges([UITraitUserInterfaceStyle.self]) { (controller: CarDisplayMapController, _: UITraitCollection) in
                controller.follow()
            }
        }
        follow()
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        follow()
    }

    override func viewSafeAreaInsetsDidChange() {
        super.viewSafeAreaInsetsDidChange()
        follow()
    }

    var isShowing: Bool {
        get { display?.isForeground ?? false }
        set { display?.isForeground = newValue }
    }

    func postPan(_ translation: CGPoint, phase: HaylenDisplay.ScrollPhase) {
        display?.postScroll(translation, phase: phase)
    }

    func postKey(_ key: String, pressed: Bool) {
        display?.postKey(key, pressed: pressed)
    }

    func remove() {
        display?.remove()
        display = nil
        hold?.release()
    }

    private func follow() {
        guard let display else {
            return
        }

        display.workArea = view.bounds.inset(by: view.safeAreaInsets)
        display.appearance = style ?? traitCollection.userInterfaceStyle
    }
}
