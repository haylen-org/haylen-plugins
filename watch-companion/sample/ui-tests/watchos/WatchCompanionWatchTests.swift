import XCTest

// The watch app shows the screens that the Lua of the phone sent, and its lap button and music toggle reach the phone, whose answer shows on the watch. The app of the phone is installed and sends its screens as it starts.
final class WatchCompanionWatchTests: XCTestCase {
    static let timeout: TimeInterval = 30

    var watch: XCUIApplication!

    override func setUp() async throws {
        continueAfterFailure = false
        await MainActor.run {
            watch = XCUIApplication(bundleIdentifier: "com.haylen.app.watch.watchkitapp")
            watch.launch()
        }
    }

    @MainActor
    func testTheScreensOfThePhoneShow() {
        XCTAssertTrue(watch.staticTexts["Distance"].waitForExistence(timeout: Self.timeout))
        XCTAssertTrue(watch.buttons["Lap"].exists)
        XCTAssertTrue(watch.switches["Music"].exists)
    }

    @MainActor
    func testALapReachesThePhoneAndItsAnswerShows() {
        let lap = watch.buttons["Lap"]
        XCTAssertTrue(lap.waitForExistence(timeout: Self.timeout))
        lap.tap()
        let answer = watch.staticTexts.matching(NSPredicate(format: "label MATCHES %@", "Lap [0-9]+ saved\\.")).firstMatch
        XCTAssertTrue(answer.waitForExistence(timeout: Self.timeout))
    }

    @MainActor
    func testTheMusicToggleReachesThePhone() {
        let music = watch.switches["Music"]
        XCTAssertTrue(music.waitForExistence(timeout: Self.timeout))
        music.tap()
        let answer = watch.staticTexts.matching(NSPredicate(format: "label MATCHES %@", "Music o(n|ff)\\.")).firstMatch
        XCTAssertTrue(answer.waitForExistence(timeout: Self.timeout))
    }

    @MainActor
    func testTheLinkOpensTheLaps() {
        let laps = watch.buttons["Laps"]
        XCTAssertTrue(laps.waitForExistence(timeout: Self.timeout))
        laps.tap()
        let lap = watch.staticTexts.matching(NSPredicate(format: "label BEGINSWITH %@ OR label == %@", "Lap 1 at", "No laps yet")).firstMatch
        XCTAssertTrue(lap.waitForExistence(timeout: Self.timeout))
    }
}
