import Foundation
import Observation
import UIKit
import WatchConnectivity
import WidgetKit

// The session of WatchConnectivity of the watch app. The screens, their images and the summary arrive in the application context, which the system keeps on the watch, so the watch app shows the last screens while the phone is away. The summary goes into the app group of the parameter "appGroup", whose file the complications read. An action goes to the phone as a message while the phone is in reach, which wakes its app, and as user info that waits on the watch otherwise.
@MainActor
@Observable
final class WatchCompanionLink: NSObject, WCSessionDelegate {
    var screens: [WatchCompanionScreen] = []
    var answer: String?
    private var images: [String: UIImage] = [:]
    private var toggles: [String: Bool] = [:]

    static let summaryFile = "watch-companion-summary.json"
    static let groupKey = "WatchCompanionAppGroup"

    override init() {
        super.init()
        WCSession.default.delegate = self
        WCSession.default.activate()
    }

    func screen(_ id: String) -> WatchCompanionScreen? {
        screens.first { $0.id == id }
    }

    func image(_ path: String) -> UIImage? {
        images[path]
    }

    // The state of a toggle that the person changed since the phone sent the screens.
    func isOn(screen: String, item: String) -> Bool? {
        toggles["\(screen)/\(item)"]
    }

    // Takes the screens, the images and the summary of an application context, each only when the context holds it.
    func apply(screens data: Data?, images given: [String: Data]?, summary: Data?) {
        if let data {
            do {
                screens = try JSONDecoder().decode([WatchCompanionScreen].self, from: data)
                toggles.removeAll()
            } catch {
                NSLog("The watch app did not read the screens of the phone: %@", String(describing: error))
            }
        }
        if let given {
            images = given.compactMapValues { UIImage(data: $0) }
        }
        if let summary {
            store(summary)
        }
    }

    // Writes the summary into the app group, which the complications read, and asks WidgetKit to draw them again.
    func store(_ summary: Data) {
        guard let group = Bundle.main.object(forInfoDictionaryKey: WatchCompanionLink.groupKey) as? String, let folder = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group) else {
            NSLog("The watch app reaches no app group, so the complications keep their summary. Name the app group in the parameter \"appGroup\" of the plugin \"watch-companion\".")
            return
        }
        do {
            try summary.write(to: folder.appending(path: WatchCompanionLink.summaryFile), options: .atomic)
        } catch {
            NSLog("The watch app did not write the summary of the complications: %@", error.localizedDescription)
            return
        }
        WidgetCenter.shared.reloadAllTimelines()
    }

    func send(screen: String, item: String, kind: WatchCompanionScreen.Item.Kind, on: Bool?) {
        if let on {
            toggles["\(screen)/\(item)"] = on
        }
        var action: [String: Any] = ["id": UUID().uuidString, "screen": screen, "item": item, "kind": kind.rawValue]
        action["on"] = on
        let data: Data
        do {
            data = try JSONSerialization.data(withJSONObject: action)
        } catch {
            answer = "The action did not encode: \(error.localizedDescription)"
            return
        }

        let session = WCSession.default
        guard session.isReachable else {
            queue(data)
            return
        }
        answer = "Waiting for the phone."
        session.sendMessage(["action": data], replyHandler: nil) { _ in
            Task { @MainActor in
                self.queue(data)
            }
        }
    }

    // Keeps an action on the watch until the phone is in reach, which hands it to the app of the phone then.
    func queue(_ data: Data) {
        WCSession.default.transferUserInfo(["action": data])
        answer = "The phone gets this once it is in reach."
    }

    func show(reply data: Data) {
        guard let reply = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else {
            return
        }
        answer = reply["text"] as? String ?? reply["error"] as? String
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {
        let context = session.receivedApplicationContext
        let screens = context["screens"] as? Data
        let images = context["images"] as? [String: Data]
        let summary = context["summary"] as? Data
        Task { @MainActor in
            self.apply(screens: screens, images: images, summary: summary)
        }
    }

    nonisolated func session(_ session: WCSession, didReceiveApplicationContext applicationContext: [String: Any]) {
        let screens = applicationContext["screens"] as? Data
        let images = applicationContext["images"] as? [String: Data]
        let summary = applicationContext["summary"] as? Data
        Task { @MainActor in
            self.apply(screens: screens, images: images, summary: summary)
        }
    }

    // The summary that the phone sent as the user info of the complications, which wakes the watch app.
    nonisolated func session(_ session: WCSession, didReceiveUserInfo userInfo: [String: Any]) {
        guard let summary = userInfo["summary"] as? Data else {
            return
        }
        Task { @MainActor in
            self.store(summary)
        }
    }

    // The answer of the phone to an action, which the watch confirms so the phone knows that it arrived.
    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any], replyHandler: @escaping ([String: Any]) -> Void) {
        let reply = message["reply"] as? Data
        replyHandler([:])
        guard let reply else {
            return
        }
        Task { @MainActor in
            self.show(reply: reply)
        }
    }
}
