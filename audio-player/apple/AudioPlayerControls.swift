import Foundation
import MediaPlayer
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// The now playing controls of the system for the Audio Player plugin: the info center and the remote commands of MediaPlayer. The lock screen, the control center and the Dynamic Island of iPhones and iPads, CarPlay, the paired Apple Watch, the now playing screen of the Apple TV, the menu bar of a Mac and the controls of Apple Vision Pro show what plays, whether the player of the platform or the mixer of the app plays it, and the commands of those controls, of the media keys and of the buttons of headsets, accessories and remotes reach the plugin.
@MainActor
final class AudioPlayerControls {
    // The commands by the names that the Lua API reads, each with the remote command of MediaPlayer that serves it.
    enum Command: String, CaseIterable {
        case play, pause, togglePlayPause, stop, next, previous, seek, setRate, setRepeat, setShuffle

        func remote(in center: MPRemoteCommandCenter) -> MPRemoteCommand {
            switch self {
            case .play: center.playCommand
            case .pause: center.pauseCommand
            case .togglePlayPause: center.togglePlayPauseCommand
            case .stop: center.stopCommand
            case .next: center.nextTrackCommand
            case .previous: center.previousTrackCommand
            case .seek: center.changePlaybackPositionCommand
            case .setRate: center.changePlaybackRateCommand
            case .setRepeat: center.changeRepeatModeCommand
            case .setShuffle: center.changeShuffleModeCommand
            }
        }
    }

    static let rates: [NSNumber] = [0.5, 0.75, 1, 1.25, 1.5, 2]

    // Hears every command with its payload, such as `{command = "seek", position = 30}`.
    var commanded: (([String: Any]) -> Void)?

    private var handlesCommands = false
    private var showing = false
    private var artworkKey: String?
    private var artwork: MPMediaItemArtwork?
    private var artworkTask: Task<Void, Never>?

    // Shows an item with the status of the queue that plays it, which holds the fields of the status of the Lua API.
    func show(_ item: AudioPlayerItem, status: [String: Any], count: Int) {
        enable()
        let state = status["state"] as? String ?? "paused"
        let playing = state == "playing"
        let rate = (status["rate"] as? NSNumber)?.doubleValue ?? 1
        var info: [String: Any] = [
            MPMediaItemPropertyTitle: item.title,
            MPMediaItemPropertyArtist: item.artist,
            MPMediaItemPropertyAlbumTitle: item.album,
            MPNowPlayingInfoPropertyElapsedPlaybackTime: (status["position"] as? NSNumber)?.doubleValue ?? 0,
            MPNowPlayingInfoPropertyPlaybackRate: playing ? rate : 0,
            MPNowPlayingInfoPropertyDefaultPlaybackRate: rate,
            MPNowPlayingInfoPropertyMediaType: MPNowPlayingInfoMediaType.audio.rawValue,
            MPNowPlayingInfoPropertyPlaybackQueueCount: count,
        ]
        if let index = (status["index"] as? NSNumber)?.intValue, index >= 0 {
            info[MPNowPlayingInfoPropertyPlaybackQueueIndex] = index
        }
        if let duration = (status["duration"] as? NSNumber)?.doubleValue, duration > 0 {
            info[MPMediaItemPropertyPlaybackDuration] = duration
        } else {
            info[MPNowPlayingInfoPropertyIsLiveStream] = true
        }
        updateArtwork(of: item)
        if let artwork {
            info[MPMediaItemPropertyArtwork] = artwork
        }

        let center = MPRemoteCommandCenter.shared()
        center.changeRepeatModeCommand.currentRepeatType = Self.repeatType(status["repeat"] as? String)
        center.changeShuffleModeCommand.currentShuffleType = status["shuffle"] as? Bool == true ? .items : .off

        let infoCenter = MPNowPlayingInfoCenter.default()
        infoCenter.nowPlayingInfo = info
        #if !os(tvOS)
        infoCenter.playbackState = playing ? .playing : (state == "paused" ? .paused : .stopped)
        #endif
        showing = true
    }

    func clear() {
        guard showing else {
            return
        }
        showing = false
        artworkTask?.cancel()
        artworkKey = nil
        artwork = nil
        let infoCenter = MPNowPlayingInfoCenter.default()
        infoCenter.nowPlayingInfo = nil
        #if !os(tvOS)
        infoCenter.playbackState = .stopped
        #endif
        for command in Command.allCases {
            command.remote(in: MPRemoteCommandCenter.shared()).isEnabled = false
        }
    }

    // Every remote command keeps its handler for the life of the process, and answers with the status `success`.
    private func enable() {
        let center = MPRemoteCommandCenter.shared()
        center.changePlaybackRateCommand.supportedPlaybackRates = Self.rates
        for command in Command.allCases {
            let remote = command.remote(in: center)
            remote.isEnabled = true
            guard !handlesCommands else {
                continue
            }
            remote.addTarget { [weak self] event in
                let payload = Self.payload(of: command, event: event)
                MainActor.assumeIsolated { self?.commanded?(payload) }
                return .success
            }
        }
        handlesCommands = true
    }

    private nonisolated static func payload(of command: Command, event: MPRemoteCommandEvent) -> [String: Any] {
        var payload: [String: Any] = ["command": command.rawValue]
        switch event {
        case let seek as MPChangePlaybackPositionCommandEvent:
            payload["position"] = seek.positionTime
        case let rate as MPChangePlaybackRateCommandEvent:
            payload["rate"] = Double(rate.playbackRate)
        case let mode as MPChangeRepeatModeCommandEvent:
            payload["repeat"] = mode.repeatType == .one ? "one" : (mode.repeatType == .all ? "all" : "off")
        case let mode as MPChangeShuffleModeCommandEvent:
            payload["shuffle"] = mode.shuffleType != .off
        default:
            break
        }
        return payload
    }

    private static func repeatType(_ mode: String?) -> MPRepeatType {
        switch mode {
        case "one": .one
        case "all": .all
        default: .off
        }
    }

    // The artwork of an item comes from its bytes or from its address, which downloads once for each item that shows, and bytes that are no PNG or JPEG image show no artwork.
    private func updateArtwork(of item: AudioPlayerItem) {
        let key = item.artworkURL?.absoluteString ?? item.artwork.map { "\($0.hashValue)" } ?? ""
        guard key != artworkKey else {
            return
        }
        artworkKey = key
        artwork = item.artwork.flatMap(Self.artwork(of:))
        artworkTask?.cancel()
        guard item.artwork == nil, let url = item.artworkURL else {
            return
        }
        artworkTask = Task { [weak self] in
            guard let (bytes, _) = try? await URLSession.shared.data(from: url), let self, self.artworkKey == key, let artwork = Self.artwork(of: bytes) else {
                return
            }
            self.artwork = artwork
            var info = MPNowPlayingInfoCenter.default().nowPlayingInfo ?? [:]
            info[MPMediaItemPropertyArtwork] = artwork
            MPNowPlayingInfoCenter.default().nowPlayingInfo = info
        }
    }

    // MediaPlayer asks the artwork for its image on a queue of its own, so the artwork belongs to no actor.
    private nonisolated static func artwork(of bytes: Data) -> MPMediaItemArtwork? {
        #if os(macOS)
        let picture = NSImage(data: bytes)
        #else
        let picture = UIImage(data: bytes)
        #endif
        guard let image = picture else {
            return nil
        }
        return MPMediaItemArtwork(boundsSize: image.size) { _ in image }
    }
}
