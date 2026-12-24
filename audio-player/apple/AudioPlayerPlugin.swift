import Foundation

// Native part of the Audio Player plugin on Apple platforms. It plays the queue of remote items and files of the app with `AudioPlayerQueue`, shows that queue or what the mixer of the app plays in the controls of `AudioPlayerControls`, applies the commands of the controls to the queue of the platform and sends every command to the app as `audio-player.command`. The queue belongs to the process, so it keeps playing while the app restarts, and the module of the app attaches to it as it loads.
@objc(AudioPlayerPlugin)
final class AudioPlayerPlugin: NSObject, HaylenPlugin {
    private var context: HaylenPluginContext!
    private let queue = AudioPlayerQueue()
    private let controls = AudioPlayerControls()

    // What the mixer of the app shows in the controls, which the commands then serve instead of the queue of the platform.
    private var mixerShown = false
    private var mixerItem: AudioPlayerItem?

    func start(with context: HaylenPluginContext) {
        self.context = context
        queue.changed = { [unowned self] in self.queueChanged() }
        queue.progressed = { [unowned self] progress in self.context.emit("progress", payload: progress, options: []) }
        queue.failed = { [unowned self] index, message in
            self.context.emit("failed", payload: ["index": index, "code": "failed", "message": message], options: [])
        }
        controls.commanded = { [unowned self] command in self.receive(command) }

        // The mixer ends with its app and so do the controls that show it, while the queue of the platform plays on.
        context.on("appStopping") { [unowned self] _ in
            if self.mixerShown {
                self.hideMixer()
            }
        }

        add("attach") { [unowned self] _ in
            ["library": false, "items": self.queue.items.map(\.fields), "status": self.queue.status]
        }
        add("setQueue") { [unowned self] params in
            guard let items = AudioPlayerItem.list(params["items"]) else {
                throw AudioPlayerFailure.invalid("The items of the queue are invalid.")
            }
            self.useQueue()
            self.queue.setQueue(items, index: Self.int(params["index"]), position: Self.double(params["position"]), play: params["play"] as? Bool ?? true)
            return nil
        }
        add("add") { [unowned self] params in
            guard let items = AudioPlayerItem.list(params["items"]) else {
                throw AudioPlayerFailure.invalid("The items to add are invalid.")
            }
            self.queue.add(items, at: Self.int(params["index"]))
            return nil
        }
        add("remove") { [unowned self] params in
            self.queue.remove(at: Self.int(params["index"]))
            return nil
        }
        add("move") { [unowned self] params in
            self.queue.move(from: Self.int(params["from"]), to: Self.int(params["to"]))
            return nil
        }
        add("play") { [unowned self] _ in
            self.queue.play()
            return nil
        }
        add("pause") { [unowned self] _ in
            self.queue.pause()
            return nil
        }
        add("stop") { [unowned self] _ in
            self.queue.stop()
            return nil
        }
        add("seek") { [unowned self] params in
            self.queue.seek(to: Self.double(params["position"]))
            return nil
        }
        add("skipTo") { [unowned self] params in
            self.queue.skip(to: Self.int(params["index"]), position: Self.double(params["position"]))
            return nil
        }
        add("next") { [unowned self] _ in
            self.queue.next()
            return nil
        }
        add("previous") { [unowned self] _ in
            self.queue.previous()
            return nil
        }
        add("setRate") { [unowned self] params in
            self.queue.setRate(Float(Self.double(params["rate"])))
            return nil
        }
        add("setRepeat") { [unowned self] params in
            self.queue.setRepeat(AudioPlayerQueue.Repeat(rawValue: params["repeat"] as? String ?? "") ?? .off)
            return nil
        }
        add("setShuffle") { [unowned self] params in
            self.queue.setShuffle(params["shuffle"] as? Bool ?? false)
            return nil
        }
        add("showMixer") { [unowned self] params in
            self.showMixer(params)
            return nil
        }
        add("hideMixer") { [unowned self] _ in
            self.hideMixer()
            return nil
        }
    }

    // Adds a handler that answers with what the block returns, or fails with the sentence of what it throws.
    private func add(_ method: String, _ handle: @escaping @MainActor ([String: Any]) throws -> [String: Any]?) {
        context.addHandler(method) { params, reply in
            do {
                reply(true, try handle(params as? [String: Any] ?? [:]))
            } catch let failure as AudioPlayerFailure {
                reply(false, failure.payload)
            } catch {
                reply(false, ["message": error.localizedDescription, "code": "failed"])
            }
            return nil
        }
    }

    private static func int(_ value: Any?) -> Int {
        (value as? NSNumber)?.intValue ?? 0
    }

    private static func double(_ value: Any?) -> Double {
        (value as? NSNumber)?.doubleValue ?? 0
    }

    private func useQueue() {
        mixerShown = false
        mixerItem = nil
    }

    private func hideMixer() {
        useQueue()
        controls.clear()
    }

    private func queueChanged() {
        context.emit("status", payload: queue.status, options: [])
        guard !mixerShown else {
            return
        }
        if let item = queue.currentItem {
            controls.show(item, status: queue.status, count: queue.items.count)
        } else {
            controls.clear()
        }
    }

    // The mixer plays the queue, so the player of the platform stops and the controls show what the Lua API tells, keeping the item it sent last.
    private func showMixer(_ params: [String: Any]) {
        if !mixerShown {
            mixerShown = true
            queue.clear()
        }
        if let item = params["item"].flatMap(AudioPlayerItem.init) {
            mixerItem = item
        }
        guard let mixerItem, params["state"] as? String != "idle" else {
            controls.clear()
            return
        }
        controls.show(mixerItem, status: params, count: Self.int(params["count"]))
    }

    // The player of the platform plays the commands itself, while the module of the app plays them for the mixer, and the app hears every one.
    private func receive(_ command: [String: Any]) {
        if !mixerShown {
            apply(command)
        }
        context.emit("command", payload: command, options: [])
    }

    private func apply(_ command: [String: Any]) {
        switch AudioPlayerControls.Command(rawValue: command["command"] as? String ?? "") {
        case .play: queue.play()
        case .pause: queue.pause()
        case .togglePlayPause: queue.playing ? queue.pause() : queue.play()
        case .stop: queue.stop()
        case .next: queue.next()
        case .previous: queue.previous()
        case .seek: queue.seek(to: Self.double(command["position"]))
        case .setRate: queue.setRate(Float(Self.double(command["rate"])))
        case .setRepeat: queue.setRepeat(AudioPlayerQueue.Repeat(rawValue: command["repeat"] as? String ?? "") ?? .off)
        case .setShuffle: queue.setShuffle(command["shuffle"] as? Bool ?? false)
        case nil: break
        }
    }
}
