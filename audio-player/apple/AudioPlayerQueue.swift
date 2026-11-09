import AVFoundation

// The queue of the Audio Player plugin on Apple platforms, which plays remote items and files of the app through an `AVQueuePlayer`. The player holds the current item and the one that follows it in the play order, so it moves from one to the next without a gap, and the queue adds the next one each time the player moved on. It streams and buffers by itself, plays while the app is in the background and keeps playing while the engine is halted or gone.
@MainActor
final class AudioPlayerQueue {
    enum Repeat: String {
        case off, one, all
    }

    // A press of previous within these seconds of the start of an item goes to the item before it, and later starts the item again.
    static let restartWindow = 3.0

    var changed: (() -> Void)?
    var progressed: (([String: Any]) -> Void)?
    var failed: ((Int, String) -> Void)?

    private(set) var items: [AudioPlayerItem] = []
    private(set) var rate: Float = 1
    private(set) var repeatMode = Repeat.off
    private(set) var shuffle = false
    private(set) var playing = false
    private(set) var ended = false

    private let player = AVQueuePlayer()
    private var order: [Int] = []
    private var slot = -1
    private var current: AVPlayerItem?
    private var upcoming: AVPlayerItem?
    private var upcomingSlot = -1
    private var rebuilding = false
    private var observations: [NSKeyValueObservation] = []
    private var itemObservation: NSKeyValueObservation?
    private var timeObserver: Any?

    init() {
        player.actionAtItemEnd = .advance
        observations.append(player.observe(\.currentItem) { [weak self] _, _ in
            MainActor.assumeIsolated { self?.advance() }
        })
        observations.append(player.observe(\.timeControlStatus) { [weak self] _, _ in
            MainActor.assumeIsolated { self?.changed?() }
        })
        timeObserver = player.addPeriodicTimeObserver(forInterval: CMTime(seconds: 0.5, preferredTimescale: 600), queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.report() }
        }
    }

    var index: Int? {
        order.indices.contains(slot) ? order[slot] : nil
    }

    var currentItem: AudioPlayerItem? {
        index.map { items[$0] }
    }

    var position: Double {
        let seconds = player.currentTime().seconds
        return seconds.isFinite ? seconds : 0
    }

    var duration: Double {
        if let seconds = current?.duration.seconds, seconds.isFinite, seconds > 0 {
            return seconds
        }
        return currentItem?.duration ?? 0
    }

    var buffered: Double {
        guard let range = current?.loadedTimeRanges.last?.timeRangeValue else {
            return 0
        }
        return range.end.seconds.isFinite ? range.end.seconds : 0
    }

    var buffering: Bool {
        playing && player.timeControlStatus == .waitingToPlayAtSpecifiedRate
    }

    var state: String {
        if items.isEmpty {
            return "idle"
        }
        if ended {
            return "ended"
        }
        return playing ? "playing" : "paused"
    }

    // The status of the queue as the Lua API reads it, with the index counting from 0 and -1 without an item.
    var status: [String: Any] {
        [
            "state": state,
            "buffering": buffering,
            "index": index ?? -1,
            "position": position,
            "duration": duration,
            "rate": Double(rate),
            "repeat": repeatMode.rawValue,
            "shuffle": shuffle,
        ]
    }

    func setQueue(_ list: [AudioPlayerItem], index first: Int, position: Double, play: Bool) {
        items = list
        arrange(first: first)
        guard !items.isEmpty else {
            clear()
            return
        }
        load(position: position, play: play)
    }

    func add(_ list: [AudioPlayerItem], at index: Int) {
        let currentIndex = self.index
        items.insert(contentsOf: list, at: index)
        order = order.map { $0 >= index ? $0 + list.count : $0 }
        let added = Array(index..<index + list.count)
        if shuffle {
            for value in added {
                order.insert(value, at: Int.random(in: slot + 1...order.count))
            }
        } else {
            order.insert(contentsOf: added, at: index)
        }
        slot = currentIndex.flatMap { value in order.firstIndex(of: value >= index ? value + list.count : value) } ?? slot
        enqueueFollowing()
        changed?()
    }

    func remove(at index: Int) {
        let removedCurrent = index == self.index
        let currentIndex = self.index
        items.remove(at: index)
        order = order.filter { $0 != index }.map { $0 > index ? $0 - 1 : $0 }
        guard !items.isEmpty else {
            clear()
            return
        }
        if removedCurrent {
            slot = min(slot, order.count - 1)
            load(position: 0, play: playing)
            return
        }
        slot = currentIndex.flatMap { value in order.firstIndex(of: value > index ? value - 1 : value) } ?? slot
        enqueueFollowing()
        changed?()
    }

    func move(from: Int, to: Int) {
        let currentIndex = index
        items.insert(items.remove(at: from), at: to)
        order = order.map { Self.shift($0, from: from, to: to) }
        if !shuffle {
            order = Array(items.indices)
        }
        slot = currentIndex.flatMap { order.firstIndex(of: Self.shift($0, from: from, to: to)) } ?? slot
        enqueueFollowing()
        changed?()
    }

    func play() {
        guard !items.isEmpty else {
            return
        }
        if ended {
            slot = 0
            load(position: 0, play: true)
            return
        }
        playing = true
        player.playImmediately(atRate: rate)
        changed?()
    }

    func pause() {
        playing = false
        player.pause()
        changed?()
    }

    // A stop keeps the queue and goes back to the start of the current item.
    func stop() {
        playing = false
        player.pause()
        player.seek(to: .zero)
        changed?()
    }

    func seek(to position: Double) {
        player.seek(to: CMTime(seconds: position, preferredTimescale: 600)) { [weak self] _ in
            MainActor.assumeIsolated { self?.changed?() }
        }
    }

    func skip(to index: Int, position: Double) {
        guard let target = order.firstIndex(of: index) else {
            return
        }
        slot = target
        load(position: position, play: playing || ended)
    }

    // A press of next goes to the next item also while the queue repeats one item, as the players of every platform do.
    func next() {
        if slot + 1 < order.count {
            slot += 1
        } else if repeatMode == .all {
            slot = 0
        } else {
            return
        }
        load(position: 0, play: playing)
    }

    func previous() {
        if position > Self.restartWindow || (slot == 0 && repeatMode != .all) {
            seek(to: 0)
            return
        }
        slot = slot > 0 ? slot - 1 : order.count - 1
        load(position: 0, play: playing)
    }

    func setRate(_ value: Float) {
        rate = value
        if playing {
            player.rate = value
        }
        changed?()
    }

    func setRepeat(_ mode: Repeat) {
        repeatMode = mode
        enqueueFollowing()
        changed?()
    }

    func setShuffle(_ value: Bool) {
        guard shuffle != value else {
            return
        }
        shuffle = value
        arrange(first: index ?? 0)
        enqueueFollowing()
        changed?()
    }

    func clear() {
        rebuilding = true
        player.removeAllItems()
        rebuilding = false
        items = []
        order = []
        slot = -1
        current = nil
        upcoming = nil
        playing = false
        ended = false
        changed?()
    }

    // The play order lists the indexes of the items, with the first item in front once the queue shuffles.
    private func arrange(first: Int) {
        order = Array(items.indices)
        if shuffle {
            order.shuffle()
            if let place = order.firstIndex(of: first) {
                order.swapAt(place, 0)
            }
        }
        slot = order.firstIndex(of: first) ?? 0
    }

    private static func shift(_ value: Int, from: Int, to: Int) -> Int {
        if value == from {
            return to
        }
        if from < to, value > from, value <= to {
            return value - 1
        }
        if to < from, value >= to, value < from {
            return value + 1
        }
        return value
    }

    // The slot that follows the current one: the same slot again for `repeat` `one`, the next one, the first one of a queue that repeats, or none at the end.
    private func following() -> Int? {
        if repeatMode == .one {
            return slot
        }
        if slot + 1 < order.count {
            return slot + 1
        }
        return repeatMode == .all && !order.isEmpty ? 0 : nil
    }

    private func makeItem(slot: Int) -> AVPlayerItem? {
        guard let url = items[order[slot]].url else {
            return nil
        }
        let item = AVPlayerItem(url: url)
        item.audioTimePitchAlgorithm = .timeDomain
        return item
    }

    // Puts the current item alone in the player, and the item that follows it after it.
    private func load(position: Double, play: Bool) {
        rebuilding = true
        player.removeAllItems()
        current = makeItem(slot: slot)
        upcoming = nil
        if let current {
            player.insert(current, after: nil)
            observe(current)
            if position > 0 {
                current.seek(to: CMTime(seconds: position, preferredTimescale: 600), completionHandler: nil)
            }
        }
        rebuilding = false
        ended = false
        enqueueFollowing()

        playing = play
        if play {
            player.playImmediately(atRate: rate)
        } else {
            player.pause()
        }
        changed?()
    }

    private func enqueueFollowing() {
        if let upcoming {
            rebuilding = true
            player.remove(upcoming)
            rebuilding = false
        }
        upcoming = nil
        guard let current, let following = following(), let item = makeItem(slot: following) else {
            return
        }
        upcomingSlot = following
        upcoming = item
        player.insert(item, after: current)
    }

    // The player moved on by itself: to the item that the queue added after the current one, or to no item at the end of the queue.
    private func advance() {
        guard !rebuilding else {
            return
        }
        guard let item = player.currentItem else {
            if current != nil {
                current = nil
                ended = true
                playing = false
                changed?()
            }
            return
        }
        guard item === upcoming else {
            return
        }
        current = item
        upcoming = nil
        slot = upcomingSlot
        observe(item)
        enqueueFollowing()
        changed?()
    }

    // An item that fails stops the queue on it, and the app picks what plays next.
    private func observe(_ item: AVPlayerItem) {
        itemObservation = item.observe(\.status) { [weak self] observed, _ in
            MainActor.assumeIsolated {
                guard let self, observed === self.current, observed.status == .failed else {
                    return
                }
                self.playing = false
                self.player.pause()
                self.failed?(self.index ?? -1, observed.error?.localizedDescription ?? "The item could not be played.")
                self.changed?()
            }
        }
    }

    private func report() {
        guard playing, current != nil else {
            return
        }
        progressed?(["position": position, "duration": duration, "buffered": buffered])
    }
}
