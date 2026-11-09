#include "../SystemPlayer.hpp"

#include <windows.h>

#include <shcore.h>
#include <shlwapi.h>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Media.Playback.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "../AudioPlayerFailure.hpp"
#include "../AudioPlayerPlugin.hpp"

namespace audio_player {

namespace foundation = winrt::Windows::Foundation;
namespace media = winrt::Windows::Media;
namespace playback = winrt::Windows::Media::Playback;
namespace streams = winrt::Windows::Storage::Streams;

// The media player of the Windows Runtime with its playback list, which streams remote items and files of the app, moves to the next item without a gap and shows the queue in the media controls of the system through its command manager. While the mixer of the app plays the queue, the player holds no source and its media controls show what the Lua API tells, with the command manager off. The frame thread calls the methods, and the player and its controls raise their events on threads of the system, which only read the player and send events.
struct SystemPlayer::State {
    using Json = nlohmann::json;

    // The media controls and the playback session count time in units of 100 nanoseconds.
    static constexpr double kUnitsPerSecond = 10000000.0;
    static constexpr double kRestartWindow = 3.0;
    static constexpr std::int64_t kProgressInterval = 500;

    explicit State(const AudioPlayerPlugin& owner) : plugin(owner) {
        player.AudioCategory(playback::MediaPlayerAudioCategory::Media);
        player.AutoPlay(false);

        // clang-format off
        player.PlaybackSession().PlaybackStateChanged([this](auto&&, auto&&) {
            tell();
        });
        player.PlaybackSession().PositionChanged([this](auto&&, auto&&) {
            report();
        });
        player.MediaEnded([this](auto&&, auto&&) {
            ended = true;
            playing = false;
            tell();
        });
        player.MediaFailed([this](auto&&, const playback::MediaPlayerFailedEventArgs& failure) {
            playing = false;
            plugin.emit("failed", {{"index", index()}, {"code", "failed"}, {"message", winrt::to_string(failure.ErrorMessage())}});
            tell();
        });
        // clang-format on

        listenToCommands();
        listenToControls();
    }

    const AudioPlayerPlugin& plugin;
    playback::MediaPlayer player;
    playback::MediaPlaybackList list{nullptr};
    std::vector<Json> items;
    std::string repeat = "off";
    std::atomic<bool> playing = false;
    std::atomic<bool> ended = false;
    std::atomic<bool> mixer = false;
    std::atomic<std::int64_t> reported = 0;
    Json mixerItem;

    static foundation::TimeSpan units(double seconds) {
        return foundation::TimeSpan(std::llround(seconds * kUnitsPerSecond));
    }

    static double seconds(foundation::TimeSpan value) {
        return static_cast<double>(value.count()) / kUnitsPerSecond;
    }

    [[nodiscard]] int index() const {
        if (list == nullptr || list.Items().Size() == 0) {
            return -1;
        }
        const std::uint32_t current = list.CurrentItemIndex();
        return current < list.Items().Size() ? static_cast<int>(current) : -1;
    }

    [[nodiscard]] double duration() const {
        const double known = seconds(player.PlaybackSession().NaturalDuration());
        if (known > 0.0) {
            return known;
        }
        const int current = index();
        return current >= 0 ? items[static_cast<std::size_t>(current)].value("duration", 0.0) : 0.0;
    }

    // The status of the queue as the Lua API reads it, with the index counting from 0 and -1 without an item.
    [[nodiscard]] Json status() const {
        const playback::MediaPlaybackState session = player.PlaybackSession().PlaybackState();
        const bool waiting = session == playback::MediaPlaybackState::Buffering || session == playback::MediaPlaybackState::Opening;
        const char* state = items.empty() ? "idle" : ended ? "ended" : playing ? "playing" : "paused";
        return {
            {"state", state}, {"buffering", playing && waiting}, {"index", index()}, {"position", seconds(player.PlaybackSession().Position())}, {"duration", duration()}, {"rate", player.PlaybackSession().PlaybackRate()}, {"repeat", repeat}, {"shuffle", list != nullptr && list.ShuffleEnabled()},
        };
    }

    void tell() const {
        if (!mixer) {
            plugin.emit("status", status());
        }
    }

    // The position changes many times a second, so the app hears it twice a second.
    void report() {
        const std::int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (mixer || !playing || now - reported < kProgressInterval) {
            return;
        }
        reported = now;
        const double total = duration();
        const double position = seconds(player.PlaybackSession().Position());
        plugin.emit("progress", {{"position", position}, {"duration", total}, {"buffered", total * player.PlaybackSession().DownloadProgress()}});
    }

    void command(Json payload, const char* name) const {
        payload["command"] = name;
        plugin.emit("command", payload);
    }

    // The command manager plays the commands of the media controls on the queue by itself, and the app hears each one.
    void listenToCommands() {
        const playback::MediaPlaybackCommandManager commands = player.CommandManager();
        // clang-format off
        commands.PlayReceived([this](auto&&, auto&&) {
            playing = true;
            command({}, "play");
        });
        commands.PauseReceived([this](auto&&, auto&&) {
            playing = false;
            command({}, "pause");
        });
        commands.NextReceived([this](auto&&, auto&&) {
            command({}, "next");
        });
        commands.PreviousReceived([this](auto&&, auto&&) {
            command({}, "previous");
        });
        commands.PositionReceived([this](auto&&, const playback::MediaPlaybackCommandManagerPositionReceivedEventArgs& event) {
            command({{"position", seconds(event.Position())}}, "seek");
        });
        commands.RateReceived([this](auto&&, const playback::MediaPlaybackCommandManagerRateReceivedEventArgs& event) {
            command({{"rate", event.PlaybackRate()}}, "setRate");
        });
        commands.ShuffleReceived([this](auto&&, const playback::MediaPlaybackCommandManagerShuffleReceivedEventArgs& event) {
            command({{"shuffle", event.IsShuffleRequested()}}, "setShuffle");
        });
        // clang-format on
    }

    // The media controls send their buttons to the app while the mixer plays the queue, since the command manager serves them otherwise.
    void listenToControls() {
        const media::SystemMediaTransportControls controls = player.SystemMediaTransportControls();
        // clang-format off
        controls.ButtonPressed([this](auto&&, const media::SystemMediaTransportControlsButtonPressedEventArgs& event) {
            if (!mixer) {
                return;
            }
            switch (event.Button()) {
            case media::SystemMediaTransportControlsButton::Play:
                command({}, "play");
                break;
            case media::SystemMediaTransportControlsButton::Pause:
                command({}, "pause");
                break;
            case media::SystemMediaTransportControlsButton::Stop:
                command({}, "stop");
                break;
            case media::SystemMediaTransportControlsButton::Next:
                command({}, "next");
                break;
            case media::SystemMediaTransportControlsButton::Previous:
                command({}, "previous");
                break;
            default:
                break;
            }
        });
        controls.PlaybackPositionChangeRequested([this](auto&&, const media::PlaybackPositionChangeRequestedEventArgs& event) {
            if (mixer) {
                command({{"position", seconds(event.RequestedPlaybackPosition())}}, "seek");
            }
        });
        controls.PlaybackRateChangeRequested([this](auto&&, const media::PlaybackRateChangeRequestedEventArgs& event) {
            if (mixer) {
                command({{"rate", event.RequestedPlaybackRate()}}, "setRate");
            }
        });
        controls.ShuffleEnabledChangeRequested([this](auto&&, const media::ShuffleEnabledChangeRequestedEventArgs& event) {
            if (mixer) {
                command({{"shuffle", event.RequestedShuffleEnabled()}}, "setShuffle");
            }
        });
        controls.AutoRepeatModeChangeRequested([this](auto&&, const media::AutoRepeatModeChangeRequestedEventArgs& event) {
            if (mixer) {
                command({{"repeat", repeatName(event.RequestedAutoRepeatMode())}}, "setRepeat");
            }
        });
        // clang-format on
    }

    static const char* repeatName(media::MediaPlaybackAutoRepeatMode mode) {
        switch (mode) {
        case media::MediaPlaybackAutoRepeatMode::Track:
            return "one";
        case media::MediaPlaybackAutoRepeatMode::List:
            return "all";
        default:
            return "off";
        }
    }

    // The bytes of an artwork reach the controls as a stream over memory, and an address as a reference that the system downloads.
    static streams::RandomAccessStreamReference artwork(const Json& fields, std::span<const HaylenBytes> buffers) {
        const std::vector<std::byte> bytes = AudioPlayerPlugin::readBytes(fields.value("artwork", Json()), buffers);
        if (!bytes.empty()) {
            winrt::com_ptr<IStream> memory;
            memory.attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()), static_cast<UINT>(bytes.size())));
            streams::IRandomAccessStream stream{nullptr};
            if (memory && SUCCEEDED(CreateRandomAccessStreamOverStream(memory.get(), BSOS_DEFAULT, winrt::guid_of<streams::IRandomAccessStream>(), winrt::put_abi(stream)))) {
                return streams::RandomAccessStreamReference::CreateFromStream(stream);
            }
        }
        const std::string address = fields.value("artworkUrl", std::string());
        return address.empty() ? nullptr : streams::RandomAccessStreamReference::CreateFromUri(foundation::Uri(winrt::to_hstring(address)));
    }

    // The address of an item, its remote address or the file address of its absolute path.
    static foundation::Uri address(const Json& fields) {
        const std::string url = fields.value("url", std::string());
        if (!url.empty()) {
            return foundation::Uri(winrt::to_hstring(url));
        }
        std::string path = fields.value("file", std::string());
        std::ranges::replace(path, '\\', '/');
        return foundation::Uri(winrt::to_hstring("file:///" + path));
    }

    static playback::MediaPlaybackItem makeItem(const Json& fields, std::span<const HaylenBytes> buffers, double start) {
        const media::Core::MediaSource source = media::Core::MediaSource::CreateFromUri(address(fields));
        playback::MediaPlaybackItem item = start > 0.0 ? playback::MediaPlaybackItem(source, units(start)) : playback::MediaPlaybackItem(source);
        const playback::MediaItemDisplayProperties display = item.GetDisplayProperties();
        display.Type(media::MediaPlaybackType::Music);
        display.MusicProperties().Title(winrt::to_hstring(fields.value("title", std::string())));
        display.MusicProperties().Artist(winrt::to_hstring(fields.value("artist", std::string())));
        display.MusicProperties().AlbumTitle(winrt::to_hstring(fields.value("album", std::string())));
        display.Thumbnail(artwork(fields, buffers));
        item.ApplyDisplayProperties(display);
        return item;
    }

    // The fields of an item without its artwork, which the app reads back when it attaches.
    static Json describe(Json fields) {
        fields.erase("artwork");
        return fields;
    }

    void useQueue() {
        if (!mixer) {
            return;
        }
        mixer = false;
        mixerItem = nullptr;
        player.SystemMediaTransportControls().DisplayUpdater().ClearAll();
        player.CommandManager().IsEnabled(true);
    }

    void setQueue(const Json& params, std::span<const HaylenBytes> buffers) {
        useQueue();
        const Json& entries = params.at("items");
        const std::size_t first = params.value("index", std::size_t{0});
        const double position = params.value("position", 0.0);
        const bool shuffle = list != nullptr && list.ShuffleEnabled();

        items.clear();
        list = playback::MediaPlaybackList();
        list.ShuffleEnabled(shuffle);
        list.AutoRepeatEnabled(repeat == "all");
        // clang-format off
        list.CurrentItemChanged([this](auto&&, auto&&) {
            tell();
        });
        // clang-format on
        for (std::size_t entry = 0; entry < entries.size(); ++entry) {
            list.Items().Append(makeItem(entries[entry], buffers, entry == first ? position : 0.0));
            items.push_back(describe(entries[entry]));
        }
        if (first < items.size()) {
            list.StartingItem(list.Items().GetAt(static_cast<std::uint32_t>(first)));
        }

        ended = false;
        player.Source(items.empty() ? nullptr : list);
        playing = params.value("play", true) && !items.empty();
        if (playing) {
            player.Play();
        }
        tell();
    }

    void add(const Json& params, std::span<const HaylenBytes> buffers) {
        const Json& entries = params.at("items");
        auto at = params.value("index", std::size_t{0});
        for (const Json& entry : entries) {
            list.Items().InsertAt(static_cast<std::uint32_t>(at), makeItem(entry, buffers, 0.0));
            items.insert(items.begin() + static_cast<std::ptrdiff_t>(at), describe(entry));
            ++at;
        }
        tell();
    }

    void remove(std::size_t at) {
        list.Items().RemoveAt(static_cast<std::uint32_t>(at));
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(at));
        if (items.empty()) {
            player.Source(nullptr);
            playing = false;
        }
        tell();
    }

    void move(std::size_t from, std::size_t to) {
        const playback::MediaPlaybackItem item = list.Items().GetAt(static_cast<std::uint32_t>(from));
        list.Items().RemoveAt(static_cast<std::uint32_t>(from));
        list.Items().InsertAt(static_cast<std::uint32_t>(to), item);
        Json fields = std::move(items[from]);
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(from));
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(to), std::move(fields));
        tell();
    }

    // A play after the end of the queue starts it again from its first item.
    void play() {
        if (items.empty()) {
            return;
        }
        if (ended) {
            ended = false;
            list.MoveTo(0);
            player.PlaybackSession().Position(units(0.0));
        }
        playing = true;
        player.Play();
        tell();
    }

    void pause() {
        playing = false;
        player.Pause();
        tell();
    }

    // A stop keeps the queue and goes back to the start of the current item.
    void stop() {
        playing = false;
        player.Pause();
        player.PlaybackSession().Position(units(0.0));
        tell();
    }

    void previous() {
        if (seconds(player.PlaybackSession().Position()) > kRestartWindow || (index() == 0 && repeat != "all")) {
            player.PlaybackSession().Position(units(0.0));
            return;
        }
        list.MovePrevious();
    }

    // The player loops the current item for `one`, and the list starts again after its end for `all`.
    void setRepeat(const std::string& mode) {
        repeat = mode;
        player.IsLoopingEnabled(mode == "one");
        if (list != nullptr) {
            list.AutoRepeatEnabled(mode == "all");
        }
        tell();
    }

    // The mixer plays the queue, so the player lets its source go and the media controls show what the Lua API tells, keeping the item it sent last.
    void showMixer(const Json& params, std::span<const HaylenBytes> buffers) {
        if (!mixer) {
            mixer = true;
            playing = false;
            items.clear();
            player.Source(nullptr);
            player.CommandManager().IsEnabled(false);
        }
        const media::SystemMediaTransportControls controls = player.SystemMediaTransportControls();
        const auto item = params.find("item");
        if (item != params.end()) {
            const media::SystemMediaTransportControlsDisplayUpdater updater = controls.DisplayUpdater();
            updater.Type(media::MediaPlaybackType::Music);
            updater.MusicProperties().Title(winrt::to_hstring(item->value("title", std::string())));
            updater.MusicProperties().Artist(winrt::to_hstring(item->value("artist", std::string())));
            updater.MusicProperties().AlbumTitle(winrt::to_hstring(item->value("album", std::string())));
            updater.Thumbnail(artwork(*item, buffers));
            updater.Update();
            mixerItem = describe(*item);
        }

        const std::string state = params.value("state", std::string());
        if (mixerItem.is_null() || state == "idle") {
            controls.IsEnabled(false);
            return;
        }
        controls.IsEnabled(true);
        controls.IsPlayEnabled(true);
        controls.IsPauseEnabled(true);
        controls.IsStopEnabled(true);
        controls.IsNextEnabled(true);
        controls.IsPreviousEnabled(true);
        controls.PlaybackStatus(state == "playing" ? media::MediaPlaybackStatus::Playing : state == "ended" ? media::MediaPlaybackStatus::Stopped : media::MediaPlaybackStatus::Paused);
        controls.PlaybackRate(params.value("rate", 1.0));
        controls.ShuffleEnabled(params.value("shuffle", false));
        const std::string mode = params.value("repeat", std::string("off"));
        controls.AutoRepeatMode(mode == "one" ? media::MediaPlaybackAutoRepeatMode::Track : mode == "all" ? media::MediaPlaybackAutoRepeatMode::List : media::MediaPlaybackAutoRepeatMode::None);

        const double total = params.value("duration", 0.0);
        if (total > 0.0) {
            media::SystemMediaTransportControlsTimelineProperties timeline;
            timeline.StartTime(units(0.0));
            timeline.MinSeekTime(units(0.0));
            timeline.EndTime(units(total));
            timeline.MaxSeekTime(units(total));
            timeline.Position(units(std::min(params.value("position", 0.0), total)));
            controls.UpdateTimelineProperties(timeline);
        }
    }

    void hideMixer() {
        const media::SystemMediaTransportControls controls = player.SystemMediaTransportControls();
        controls.DisplayUpdater().ClearAll();
        controls.IsEnabled(false);
        mixerItem = nullptr;
    }

    Json handle(std::string_view method, const Json& params, std::span<const HaylenBytes> buffers) {
        if (method == "attach") {
            return {{"library", false}, {"items", items}, {"status", status()}};
        }
        if (method == "showMixer") {
            showMixer(params, buffers);
            return nullptr;
        }
        if (method == "hideMixer") {
            hideMixer();
            return nullptr;
        }
        if (method == "setQueue") {
            setQueue(params, buffers);
            return nullptr;
        }
        if (list == nullptr || items.empty()) {
            return nullptr;
        }

        const playback::MediaPlaybackSession session = player.PlaybackSession();
        if (method == "add") {
            add(params, buffers);
        } else if (method == "remove") {
            remove(params.value("index", std::size_t{0}));
        } else if (method == "move") {
            move(params.value("from", std::size_t{0}), params.value("to", std::size_t{0}));
        } else if (method == "play") {
            play();
        } else if (method == "pause") {
            pause();
        } else if (method == "stop") {
            stop();
        } else if (method == "seek") {
            session.Position(units(params.value("position", 0.0)));
        } else if (method == "skipTo") {
            list.MoveTo(params.value("index", std::uint32_t{0}));
            session.Position(units(params.value("position", 0.0)));
        } else if (method == "next") {
            list.MoveNext();
        } else if (method == "previous") {
            previous();
        } else if (method == "setRate") {
            session.PlaybackRate(params.value("rate", 1.0));
            tell();
        } else if (method == "setRepeat") {
            setRepeat(params.value("repeat", std::string("off")));
        } else if (method == "setShuffle") {
            list.ShuffleEnabled(params.value("shuffle", false));
            tell();
        }
        return nullptr;
    }
};

SystemPlayer::SystemPlayer(const AudioPlayerPlugin& owner) : state(std::make_unique<State>(owner)) {}

SystemPlayer::~SystemPlayer() = default;

// A failure of the Windows Runtime answers the call with its message.
nlohmann::json SystemPlayer::handle(std::string_view method, const nlohmann::json& params, std::span<const HaylenBytes> buffers) {
    try {
        return state->handle(method, params, buffers);
    } catch (const winrt::hresult_error& failure) {
        throw AudioPlayerFailure(winrt::to_string(failure.message()), "failed");
    } catch (const nlohmann::json::exception&) {
        throw AudioPlayerFailure("The parameters of the call are invalid.", "invalidParams");
    }
}

} // namespace audio_player
