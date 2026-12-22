import Foundation
import WatchConnectivity

// The native part of the plugin on iPhones. It activates the session of WatchConnectivity while the app launches, so an action of the watch app wakes the app in the background. The screens, their images and the summary travel in the application context, which the watch keeps for when the phone is away, and the summary also travels as the user info of the complications, which wakes the watch app to update them while the daily budget of the system lasts. Each action of the watch holds the engine, which starts the app without a window when none runs, and reaches Lua as the retained event `action`, whose answer goes back to the watch.
@objc(WatchCompanionPlugin)
final class WatchCompanionPlugin: NSObject, HaylenPlugin, WCSessionDelegate {
    struct State: Encodable {
        let supported: Bool
        let paired: Bool
        let installed: Bool
        let reachable: Bool
        let complicationTransfers: Int
    }

    struct Summary: Codable {
        let title: String
        let text: String
        let value: Double?
        let min: Double?
        let max: Double?
    }

    struct Reply: Decodable {
        let id: String
        let text: String?
    }

    struct Empty: Decodable {}

    // An action of the watch that waits for the answer of Lua, with the hold of the engine and the bound of its wait. An action that waited on the watch while the phone was away gets no answer on the watch.
    struct Pending {
        let hold: HaylenEngineHold?
        let bound: Task<Void, Never>
        let queued: Bool
    }

    static let reason = "watch"
    static let replySeconds = 20.0

    private var context: HaylenPluginContext!
    private var activated = false
    private var activation: [CheckedContinuation<Void, Never>] = []
    private var pending: [String: Pending] = [:]

    func start(with context: HaylenPluginContext) {
        self.context = context
        context.addHandler("state") { [unowned self] (_: Empty) async throws -> State in
            await self.ready()
            return self.state()
        }
        context.addHandler("setScreens") { [unowned self] params, reply in
            let payload = params as? [String: Any] ?? [:]
            let task = Task { @MainActor in
                do {
                    try await self.setScreens(payload)
                    reply(true, true)
                } catch let failure as HaylenFailure {
                    reply(false, ["message": failure.message, "code": failure.code ?? "failed"])
                } catch {
                    reply(false, ["message": String(describing: error), "code": "failed"])
                }
            }
            return {
                task.cancel()
            }
        }
        context.addHandler("setSummary") { [unowned self] (summary: Summary) async throws -> Bool in
            try await self.setSummary(summary)
            return true
        }
        context.addHandler("reply") { [unowned self] (reply: Reply) async throws -> Bool in
            try await self.answer(reply.id, text: reply.text)
            return true
        }
        if WCSession.isSupported() {
            WCSession.default.delegate = self
            WCSession.default.activate()
        }
    }

    // Waits until the session finished its activation, at once on a phone that pairs with no watch at all, such as an iPad.
    func ready() async {
        guard WCSession.isSupported(), !activated else {
            return
        }
        await withCheckedContinuation { activation.append($0) }
    }

    func state() -> State {
        guard WCSession.isSupported() else {
            return State(supported: false, paired: false, installed: false, reachable: false, complicationTransfers: 0)
        }
        let session = WCSession.default
        return State(supported: true, paired: session.isPaired, installed: session.isWatchAppInstalled, reachable: session.isReachable, complicationTransfers: session.remainingComplicationUserInfoTransfers)
    }

    // Waits for the session and fails when no watch with the watch app pairs with the phone, which takes no application context then.
    func watch() async throws -> WCSession {
        guard WCSession.isSupported() else {
            throw HaylenFailure("This device pairs with no Apple Watch.", code: "unsupported")
        }
        await ready()
        let session = WCSession.default
        guard session.isPaired else {
            throw HaylenFailure("No Apple Watch pairs with this iPhone.", code: "unavailable")
        }
        guard session.isWatchAppInstalled else {
            throw HaylenFailure("The watch app is not installed on the Apple Watch of this iPhone. It installs with the app, unless the person turned off the automatic installs of the Watch app.", code: "unavailable")
        }
        return session
    }

    // Replaces the application context with the keys of a change on top of the context that the phone sent last, so the screens and the summary stay together.
    func update(_ session: WCSession, _ change: [String: Any]) throws {
        let next = session.applicationContext.merging(change) { _, new in new }
        do {
            try session.updateApplicationContext(next)
        } catch {
            throw HaylenFailure("The system did not send the change to the watch: \(error.localizedDescription)", code: "failed")
        }
    }

    func setScreens(_ payload: [String: Any]) async throws {
        let session = try await watch()
        let screens = try JSONSerialization.data(withJSONObject: payload["screens"] ?? [])
        let images = payload["images"] as? [String: Data] ?? [:]
        try update(session, ["screens": screens, "images": images])
    }

    // Sends the summary in the application context and, while a complication of the app shows on the watch face, as the user info of the complications, which wakes the watch app at once while the budget of the day lasts and arrives as plain user info once it ran out.
    func setSummary(_ summary: Summary) async throws {
        let session = try await watch()
        let data = try JSONEncoder().encode(summary)
        try update(session, ["summary": data])
        if session.isComplicationEnabled {
            session.transferCurrentComplicationUserInfo(["summary": data])
        }
    }

    func emitState() {
        do {
            try context.emit("stateChanged", state(), options: .retain)
        } catch {
            NSLog("The plugin \"watch-companion\" did not encode the state of the watch: %@", String(describing: error))
        }
    }

    // Holds the engine for an action of the watch and hands it to Lua, and answers the watch on its own once the bound passes without an answer of Lua.
    func receive(_ data: Data, queued: Bool) {
        guard var action = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any], let id = action["id"] as? String, pending[id] == nil else {
            NSLog("The plugin \"watch-companion\" dropped an action of the watch app that holds no id or that it handles already.")
            return
        }
        action["queued"] = queued
        let bound = Task { [weak self] in
            do {
                try await Task.sleep(for: .seconds(WatchCompanionPlugin.replySeconds))
            } catch {
                // Lua answered first, which cancelled the bound.
                return
            }
            await self?.expire(id)
        }
        pending[id] = Pending(hold: context.holdEngine(WatchCompanionPlugin.reason), bound: bound, queued: queued)
        context.emit("action", payload: action, options: .retain)
    }

    // Tells the watch that Lua left its action unanswered.
    func expire(_ id: String) async {
        guard let waiting = pending.removeValue(forKey: id) else {
            return
        }
        waiting.hold?.release()
        if !waiting.queued {
            await send(id, ["id": id, "error": "The app of the phone did not answer within \(Int(WatchCompanionPlugin.replySeconds)) seconds."])
        }
    }

    // Lets the hold of an action go and sends the answer of Lua to the watch, unless the action waited on the watch while the phone was away.
    func answer(_ id: String, text: String?) async throws {
        guard let waiting = pending.removeValue(forKey: id) else {
            throw HaylenFailure("The action \"\(id)\" of the watch waits for no answer, since its \(Int(WatchCompanionPlugin.replySeconds)) seconds passed or it was answered already.", code: "expired")
        }
        waiting.bound.cancel()
        waiting.hold?.release()
        if !waiting.queued {
            var answer: [String: Any] = ["id": id]
            answer["text"] = text
            await send(id, answer)
        }
    }

    // Sends an answer to the watch, which confirms that it took it, and tells Lua with the event `answerFailed` when the watch does not take it.
    func send(_ id: String, _ answer: [String: Any]) async {
        do {
            let data = try JSONSerialization.data(withJSONObject: answer)
            try await withCheckedThrowingContinuation { (taken: CheckedContinuation<Void, Error>) in
                WCSession.default.sendMessage(
                    ["reply": data],
                    replyHandler: { _ in
                        taken.resume()
                    },
                    errorHandler: { error in
                        taken.resume(throwing: error)
                    })
            }
        } catch {
            context.emit("answerFailed", payload: ["id": id, "message": "The watch did not take the answer: \(error.localizedDescription)"], options: [])
        }
    }

    nonisolated func session(_ session: WCSession, activationDidCompleteWith activationState: WCSessionActivationState, error: Error?) {
        if let error {
            NSLog("The session of WatchConnectivity did not activate: %@", error.localizedDescription)
        }
        Task { @MainActor in
            self.activated = true
            let waiting = self.activation
            self.activation.removeAll()
            waiting.forEach { $0.resume() }
            self.emitState()
        }
    }

    nonisolated func sessionDidBecomeInactive(_ session: WCSession) {}

    // The person paired another watch, so the session activates again for it.
    nonisolated func sessionDidDeactivate(_ session: WCSession) {
        session.activate()
    }

    nonisolated func sessionWatchStateDidChange(_ session: WCSession) {
        Task { @MainActor in
            self.emitState()
        }
    }

    nonisolated func sessionReachabilityDidChange(_ session: WCSession) {
        Task { @MainActor in
            self.emitState()
        }
    }

    // An action that the watch sent while the phone was in reach, which wakes the app in the background.
    nonisolated func session(_ session: WCSession, didReceiveMessage message: [String: Any]) {
        guard let data = message["action"] as? Data else {
            return
        }
        Task { @MainActor in
            self.receive(data, queued: false)
        }
    }

    // An action that waited on the watch while the phone was away.
    nonisolated func session(_ session: WCSession, didReceiveUserInfo userInfo: [String: Any]) {
        guard let data = userInfo["action"] as? Data else {
            return
        }
        Task { @MainActor in
            self.receive(data, queued: true)
        }
    }
}
