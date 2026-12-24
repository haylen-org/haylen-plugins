import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The car display of CarPlay shows the sample in the category that the build profile gives it: the map that a navigation app draws, and every template that the category allows, each opened from the list of the templates. CarPlay draws the templates in a process of the system, so the test drives the car display through the CarPlay apps of the system. Only the Simulator app attaches the CarPlay display of a simulator, so without one the test is skipped.
class CarPlayTests: HaylenUiTestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"
    static let appName = "Haylen Car Display"
    static let categoryLine = "The category of the app here is "
    static let slideTimeout: TimeInterval = 10
    // The red of the places on the map that the app draws, and how far a pixel of it may stray.
    static let place = (red: 0xE4, green: 0x57, blue: 0x2E)
    static let tolerance = 40

    // The templates that the list of each category opens, besides the ones that every category allows.
    static let common = ["Information", "Tabs", "Grid", "Voice control", "Action sheet"]
    static let extra = [
        "navigation": ["Search"],
        "parking": ["Points of interest"],
        "drivingTask": ["Points of interest"],
        "publicSafety": ["Points of interest", "Search", "Now playing"],
        "communication": ["Now playing"],
        "audio": ["Search", "Now playing"],
    ]

    func testTheAppDrawsTheMapOfTheCar() throws {
        let carPlay = try attachedCarPlay()
        try XCTSkipUnless(try category() == "navigation", "Only the navigation apps of CarPlay draw the map of the car.")
        openApp(in: carPlay)
        let car = XCUIApplication(bundleIdentifier: Self.templates)
        waitFor(labeled("Alert", in: car))
        waitUntil("The map of the car does not show the places that the app draws.") {
            showsPlaces(car.windows.firstMatch.screenshot().image)
        }
    }

    func testTheCarShowsEveryTemplateOfTheCategory() throws {
        let carPlay = try attachedCarPlay()
        let category = try category()
        openApp(in: carPlay)
        let car = XCUIApplication(bundleIdentifier: Self.templates)
        if category == "navigation" {
            tapInCar("Templates", car)
        }

        let extra = try XCTUnwrap(Self.extra[category], "The test knows no templates of the category \"\(category)\".")
        for template in extra + (category == "audio" ? Self.common.filter { $0 != "Information" } : Self.common) {
            waitFor(labeled(template, in: car))
        }
        for template in extra {
            show(template, in: car)
        }
        if category != "audio" {
            show("Information", content: "Open all day", in: car)
        }
        show("Grid", content: "Lighthouse", in: car)

        tapInCar("Voice control", car)
        waitFor(labeled("Say the name of a place", in: car))
        waitUntil("The app must dismiss the voice control.") {
            isShowing(labeled("Grid", in: car), timeout: 1)
        }

        tapInCar("Action sheet", car)
        tapInCar("Send the place", car)
        tapInCar("Tabs", car)
        tapInCar("Saved", car)
        waitFor(labeled("Lighthouse", in: car))
        tapInCar("Home", car)
        tapInCar("Back to the start", car)

        tapInCar("Alert", car)
        waitFor(labeled("You arrive in 5 minutes", in: car))
        tapInCar("OK", car)
        waitUntil("The alert must leave the car display.") {
            !labeled("You arrive in 5 minutes", in: car).exists
        }
    }

    // A pick in the grid goes back to the list, and the action of a place goes back to the first template.
    func testTheAppGoesBackByItself() throws {
        let carPlay = try attachedCarPlay()
        let category = try category()
        openApp(in: carPlay)
        let car = XCUIApplication(bundleIdentifier: Self.templates)
        if category == "navigation" {
            tapInCar("Templates", car)
        }

        tapInCar("Grid", car)
        tapInCar("Lighthouse", car)
        waitUntil("The app must go back from the grid to the list of the templates.") {
            isShowing(labeled("Tabs", in: car), timeout: 1)
        }

        // The apps that play sound have no information template.
        if category != "audio" {
            tapInCar("Information", car)
            tapInCar("Go", car)
            let start = labeled(category == "navigation" ? "Places" : "Tabs", in: car)
            waitUntil("The app must go back from the place to its first template.") {
                isShowing(start, timeout: 1)
            }
        }
    }

    // CarPlay keeps showing the last app it opened, so each test leaves it on its home screen of apps.
    override func tearDownApp() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        if carPlay.state != .notRunning {
            showHomeScreen(of: carPlay)
        }
        try super.tearDownApp()
    }

    func attachedCarPlay() throws -> XCUIApplication {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app.")
        return carPlay
    }

    // The category that the phone writes in its log, such as "navigation".
    func category() throws -> String {
        let line = waitFor(element(startingWith: Self.categoryLine)).label
        return try XCTUnwrap(line.split(separator: "\"").dropFirst().first.map(String.init), "The log names no category in \"\(line)\".")
    }

    func openApp(in carPlay: XCUIApplication) {
        showHomeScreen(of: carPlay)
        labeled(Self.appName, in: carPlay).tap()
    }

    // The home button of the status bar of CarPlay leaves an app for the home screen of apps or the Dashboard, whichever showed last, and moves between the two.
    func showHomeScreen(of carPlay: XCUIApplication) {
        let icon = labeled(Self.appName, in: carPlay)
        for _ in 0..<2 where !isShowing(icon, timeout: 5) {
            carPlay.descendants(matching: .any)["CARStatusBarHomeButton"].tap()
        }
        waitUntil("CarPlay must show its home screen of apps with the icon of the app.") {
            icon.exists && icon.isHittable
        }
    }

    // Opens the example of a template from the list, which leaves the screen, and goes back to the list with the button of the car.
    func show(_ template: String, content: String? = nil, in car: XCUIApplication) {
        let item = labeled("Grid", in: car)
        tapInCar(template, car)
        if let content {
            waitFor(labeled(content, in: car))
        }
        waitUntil("The car must show the example of \"\(template)\" over the list.") {
            !item.exists || !item.isHittable
        }
        car.navigationBars.buttons.firstMatch.tap()
        XCTAssertTrue(isShowing(item, timeout: Self.slideTimeout), "The car must go back from \"\(template)\" to the list of the templates.")
    }

    func tapInCar(_ label: String, _ car: XCUIApplication) {
        let element = labeled(label, in: car)
        XCTAssertTrue(isShowing(element, timeout: Self.timeout), "The car shows no \"\(label)\".")
        element.tap()
    }

    // A screen of CarPlay slides in, so its elements take a tap only once it stopped.
    func isShowing(_ element: XCUIElement, timeout: TimeInterval) -> Bool {
        let shown = XCTNSPredicateExpectation(predicate: NSPredicate(format: "exists == true AND hittable == true"), object: element)
        return XCTWaiter.wait(for: [shown], timeout: timeout) == .completed
    }

    func labeled(_ label: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label == %@", label)).firstMatch
    }

    // Whether a pixel of the picture shows the red of the places.
    func showsPlaces(_ picture: UIImage) -> Bool {
        guard let image = picture.cgImage else {
            return false
        }

        var pixels = [UInt8](repeating: 0, count: image.width * image.height * 4)
        let drawn = pixels.withUnsafeMutableBytes { bytes in
            let context = CGContext(data: bytes.baseAddress, width: image.width, height: image.height, bitsPerComponent: 8, bytesPerRow: image.width * 4, space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            context?.draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
            return context != nil
        }
        return drawn && stride(from: 0, to: pixels.count, by: 4).contains { index in
            abs(Int(pixels[index]) - Self.place.red) + abs(Int(pixels[index + 1]) - Self.place.green) + abs(Int(pixels[index + 2]) - Self.place.blue) < Self.tolerance
        }
    }
}
#endif
