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
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../AudioPlayerFailure.hpp"

namespace audio_player_plugin {

namespace foundation = winrt::Windows::Foundation;
namespace media = winrt::Windows::Media;
namespace playback = winrt::Windows::Media::Playback;
namespace streams = winrt::Windows::Storage::Streams;

// The media player of the Windows Runtime with its playback list, which streams remote items and files of the app, moves to the next item without a gap and shows the queue in the media controls of the system through its command manager. While the mixer of the app plays the queue, the player holds no source and its media controls show what the Lua API tells, with the command manager off. The frame thread calls the methods, and the player and its controls raise their events on threads of the system, which hold the state weakly, read the queue under its mutex and send events.
struct SystemPlayer::State : std::enable_shared_from_this<State> {
    using Json = nlohmann::json;

    // The media controls and the playback session count time in units of 100 nanoseconds.
    static constexpr double kUnitsPerSecond = 10000000.0;
    static constexpr double kRestartWindow = 3.0;
    static constexpr std::int64_t kProgressInterval = 500;

    explicit State(AudioPlayerBridge value) : bridge(std::move(value)) {}

    playback::MediaPlayer player{nullptr};
    // Guards the bridge, the list and the items, which only the frame thread changes and which the events read, and the repeat mode, which the media controls change too.
    mutable std::mutex mutex;
    AudioPlayerBridge bridge;
    playback::MediaPlaybackList list{nullptr};
    std::vector<Json> items;
    std::string repeat = "off";
    std::atomic<bool> playing = false;
    std::atomic<bool> ended = false;
    std::atomic<bool> mixer = false;
    std::atomic<bool> shuffle = false;
    std::atomic<std::int64_t> reported = 0;
    Json mixerItem;

    // Makes the player with the first call that needs it, so an app that plays nothing makes none.
    void open() {
        if (player != nullptr) {
            return;
        }
        player = playback::MediaPlayer();
        player.AudioCategory(playback::MediaPlayerAudioCategory::Media);
        player.AutoPlay(false);
        listen();
    }

    void listen() {
        const std::weak_ptr<State> weak = weak_from_this();
        // clang-format off
        player.PlaybackSession().PlaybackStateChanged([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->tell();
            }
        });
        player.PlaybackSession().PlaybackRateChanged([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->tell();
            }
        });
        player.PlaybackSession().PositionChanged([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->report();
            }
        });
        player.MediaEnded([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->ended = true;
                state->playing = false;
                state->tell();
            }
        });
        player.MediaFailed([weak](auto&&, const playback::MediaPlayerFailedEventArgs& failure) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->playing = false;
                state->emit("failed", {{"index", state->read().getIndex()}, {"code", "failed"}, {"message", winrt::to_string(failure.ErrorMessage())}});
                state->tell();
            }
        });
        // clang-format on

        listenToCommands();
        listenToControls();
    }

    // Closes the player on the frame thread, which takes its media controls away, and an event that still runs finds it closed. No app hears of a failure anymore, and the last reference to the player ends it then.
    void close() noexcept {
        if (player == nullptr) {
            return;
        }
        try {
            player.Close();
        } catch (const winrt::hresult_error&) {
            player = nullptr;
        }
    }

    // What the events read of the queue: its list, the seconds that the app gave the current item and the repeat mode.
    struct Queue {
        playback::MediaPlaybackList list{nullptr};
        std::vector<double> durations;
        std::string repeat;

        [[nodiscard]] int getIndex() const {
            if (list == nullptr) {
                return -1;
            }
            const std::uint32_t current = list.CurrentItemIndex();
            return current < durations.size() ? static_cast<int>(current) : -1;
        }
    };

    static foundation::TimeSpan units(double seconds) {
        return foundation::TimeSpan(std::llround(seconds * kUnitsPerSecond));
    }

    static double seconds(foundation::TimeSpan value) {
        return static_cast<double>(value.count()) / kUnitsPerSecond;
    }

    [[nodiscard]] Queue read() const {
        const std::lock_guard lock(mutex);
        Queue queue{.list = list, .durations = {}, .repeat = repeat};
        for (const Json& item : items) {
            queue.durations.push_back(item.value("duration", 0.0));
        }
        return queue;
    }

    [[nodiscard]] double readDuration(const Queue& queue) const {
        const double known = seconds(player.PlaybackSession().NaturalDuration());
        if (known > 0.0) {
            return known;
        }
        const int current = queue.getIndex();
        return current >= 0 ? queue.durations[static_cast<std::size_t>(current)] : 0.0;
    }

    void emit(std::string_view event, const Json& payload) const {
        std::unique_lock lock(mutex);
        const AudioPlayerBridge target = bridge;
        lock.unlock();
        target.emit(event, payload);
    }

    // The status of the queue as the Lua API reads it, with the index counting from 0 and -1 without an item.
    [[nodiscard]] Json status() const {
        if (player == nullptr) {
            return {{"state", "idle"}, {"index", -1}};
        }
        const Queue queue = read();
        const playback::MediaPlaybackState session = player.PlaybackSession().PlaybackState();
        const bool waiting = session == playback::MediaPlaybackState::Buffering || session == playback::MediaPlaybackState::Opening;
        const char* stateName = queue.durations.empty() ? "idle" : ended ? "ended" : playing ? "playing" : "paused";
        return {
            {"state", stateName}, {"buffering", playing && waiting}, {"index", queue.getIndex()}, {"position", seconds(player.PlaybackSession().Position())}, {"duration", readDuration(queue)}, {"rate", player.PlaybackSession().PlaybackRate()}, {"repeat", queue.repeat}, {"shuffle", shuffle.load()},
        };
    }

    void tell() const {
        if (!mixer) {
            emit("status", status());
        }
    }

    // The position changes many times a second, so the app hears it twice a second.
    void report() {
        const std::int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (mixer || !playing || now - reported < kProgressInterval) {
            return;
        }
        reported = now;
        const double total = readDuration(read());
        const double position = seconds(player.PlaybackSession().Position());
        emit("progress", {{"position", position}, {"duration", total}, {"buffered", total * player.PlaybackSession().DownloadProgress()}});
    }

    void command(Json payload, const char* name) const {
        payload["command"] = name;
        emit("command", payload);
    }

    // The command manager plays the commands of the media controls on the queue by itself, and the app hears each one.
    void listenToCommands() {
        const std::weak_ptr<State> weak = weak_from_this();
        const playback::MediaPlaybackCommandManager commands = player.CommandManager();
        // clang-format off
        commands.PlayReceived([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->playing = true;
                state->command({}, "play");
            }
        });
        commands.PauseReceived([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->playing = false;
                state->command({}, "pause");
            }
        });
        commands.NextReceived([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->command({}, "next");
            }
        });
        commands.PreviousReceived([weak](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->command({}, "previous");
            }
        });
        commands.PositionReceived([weak](auto&&, const playback::MediaPlaybackCommandManagerPositionReceivedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->command({{"position", seconds(event.Position())}}, "seek");
            }
        });
        commands.RateReceived([weak](auto&&, const playback::MediaPlaybackCommandManagerRateReceivedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->command({{"rate", event.PlaybackRate()}}, "setRate");
            }
        });
        commands.ShuffleReceived([weak](auto&&, const playback::MediaPlaybackCommandManagerShuffleReceivedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->shuffle = event.IsShuffleRequested();
                state->command({{"shuffle", event.IsShuffleRequested()}}, "setShuffle");
                state->tell();
            }
        });
        commands.AutoRepeatModeReceived([weak](auto&&, const playback::MediaPlaybackCommandManagerAutoRepeatModeReceivedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                const char* mode = repeatName(event.AutoRepeatMode());
                state->keepRepeat(mode);
                state->command({{"repeat", mode}}, "setRepeat");
                state->tell();
            }
        });
        // clang-format on
    }

    // The media controls send their buttons to the app while the mixer plays the queue, since the command manager serves them otherwise.
    void listenToControls() {
        const std::weak_ptr<State> weak = weak_from_this();
        const media::SystemMediaTransportControls controls = player.SystemMediaTransportControls();
        // clang-format off
        controls.ButtonPressed([weak](auto&&, const media::SystemMediaTransportControlsButtonPressedEventArgs& event) {
            const std::shared_ptr<State> state = weak.lock();
            if (!state || !state->mixer) {
                return;
            }
            switch (event.Button()) {
            case media::SystemMediaTransportControlsButton::Play:
                state->command({}, "play");
                break;
            case media::SystemMediaTransportControlsButton::Pause:
                state->command({}, "pause");
                break;
            case media::SystemMediaTransportControlsButton::Stop:
                state->command({}, "stop");
                break;
            case media::SystemMediaTransportControlsButton::Next:
                state->command({}, "next");
                break;
            case media::SystemMediaTransportControlsButton::Previous:
                state->command({}, "previous");
                break;
            default:
                break;
            }
        });
        controls.PlaybackPositionChangeRequested([weak](auto&&, const media::PlaybackPositionChangeRequestedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock(); state && state->mixer) {
                state->command({{"position", seconds(event.RequestedPlaybackPosition())}}, "seek");
            }
        });
        controls.PlaybackRateChangeRequested([weak](auto&&, const media::PlaybackRateChangeRequestedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock(); state && state->mixer) {
                state->command({{"rate", event.RequestedPlaybackRate()}}, "setRate");
            }
        });
        controls.ShuffleEnabledChangeRequested([weak](auto&&, const media::ShuffleEnabledChangeRequestedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock(); state && state->mixer) {
                state->command({{"shuffle", event.RequestedShuffleEnabled()}}, "setShuffle");
            }
        });
        controls.AutoRepeatModeChangeRequested([weak](auto&&, const media::AutoRepeatModeChangeRequestedEventArgs& event) {
            if (const std::shared_ptr<State> state = weak.lock(); state && state->mixer) {
                state->command({{"repeat", repeatName(event.RequestedAutoRepeatMode())}}, "setRepeat");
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
        const std::vector<std::byte> bytes = AudioPlayerBridge::readBytes(fields.value("artwork", Json()), buffers);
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

        const playback::MediaPlaybackList queue;
        std::vector<Json> fields;
        queue.ShuffleEnabled(shuffle);
        queue.AutoRepeatEnabled(read().repeat == "all");
        // clang-format off
        queue.CurrentItemChanged([weak = weak_from_this()](auto&&, auto&&) {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->tell();
            }
        });
        // clang-format on
        for (std::size_t entry = 0; entry < entries.size(); ++entry) {
            queue.Items().Append(makeItem(entries[entry], buffers, entry == first ? position : 0.0));
            fields.push_back(describe(entries[entry]));
        }
        if (first < fields.size()) {
            queue.StartingItem(queue.Items().GetAt(static_cast<std::uint32_t>(first)));
        }
        {
            const std::lock_guard lock(mutex);
            list = queue;
            items = std::move(fields);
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
            const std::lock_guard lock(mutex);
            items.insert(items.begin() + static_cast<std::ptrdiff_t>(at), describe(entry));
            ++at;
        }
        tell();
    }

    void remove(std::size_t at) {
        list.Items().RemoveAt(static_cast<std::uint32_t>(at));
        {
            const std::lock_guard lock(mutex);
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(at));
        }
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
        {
            const std::lock_guard lock(mutex);
            Json fields = std::move(items[from]);
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(from));
            items.insert(items.begin() + static_cast<std::ptrdiff_t>(to), std::move(fields));
        }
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
        const Queue queue = read();
        if (seconds(player.PlaybackSession().Position()) > kRestartWindow || (queue.getIndex() == 0 && queue.repeat != "all")) {
            player.PlaybackSession().Position(units(0.0));
            return;
        }
        list.MovePrevious();
    }

    // The next queue keeps the mode that the app or the media controls set last.
    void keepRepeat(const std::string& mode) {
        const std::lock_guard lock(mutex);
        repeat = mode;
    }

    // The player loops the current item for `one`, and the list starts again after its end for `all`.
    void setRepeat(const std::string& mode) {
        keepRepeat(mode);
        player.IsLoopingEnabled(mode == "one");
        if (list != nullptr) {
            list.AutoRepeatEnabled(mode == "all");
        }
        tell();
    }

    // The next queue keeps the order that the app or the media controls set last.
    void setShuffle(bool enabled) {
        shuffle = enabled;
        if (list != nullptr) {
            list.ShuffleEnabled(enabled);
        }
        tell();
    }

    // The mixer plays the queue, so the player lets its source go and the media controls show what the Lua API tells, keeping the item it sent last.
    void showMixer(const Json& params, std::span<const HaylenBytes> buffers) {
        if (!mixer) {
            mixer = true;
            playing = false;
            {
                const std::lock_guard lock(mutex);
                items.clear();
            }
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

        const std::string mixerState = params.value("state", std::string());
        if (mixerItem.is_null() || mixerState == "idle") {
            controls.IsEnabled(false);
            return;
        }
        controls.IsEnabled(true);
        controls.IsPlayEnabled(true);
        controls.IsPauseEnabled(true);
        controls.IsStopEnabled(true);
        controls.IsNextEnabled(true);
        controls.IsPreviousEnabled(true);
        controls.PlaybackStatus(mixerState == "playing" ? media::MediaPlaybackStatus::Playing : mixerState == "ended" ? media::MediaPlaybackStatus::Stopped : media::MediaPlaybackStatus::Paused);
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
        if (player == nullptr) {
            return;
        }
        const media::SystemMediaTransportControls controls = player.SystemMediaTransportControls();
        controls.DisplayUpdater().ClearAll();
        controls.IsEnabled(false);
        mixerItem = nullptr;
    }

    Json handle(std::string_view method, const Json& params, std::span<const HaylenBytes> buffers) {
        if (method == "attach") {
            return {{"library", false}, {"items", items}, {"status", status()}};
        }
        if (method == "hideMixer") {
            hideMixer();
            return nullptr;
        }
        open();
        if (method == "showMixer") {
            showMixer(params, buffers);
            return nullptr;
        }
        if (method == "setQueue") {
            setQueue(params, buffers);
            return nullptr;
        }
        if (method == "setRepeat") {
            setRepeat(params.value("repeat", std::string("off")));
            return nullptr;
        }
        if (method == "setShuffle") {
            setShuffle(params.value("shuffle", false));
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
        }
        return nullptr;
    }
};

SystemPlayer::SystemPlayer(AudioPlayerBridge value) : state(std::make_shared<State>(std::move(value))) {}

SystemPlayer::~SystemPlayer() {
    state->close();
}

void SystemPlayer::setBridge(const AudioPlayerBridge& value) {
    const std::lock_guard lock(state->mutex);
    state->bridge = value;
}

// The queue of the player plays on while an app restarts, and that of the mixer ends with the app.
bool SystemPlayer::outlivesApp() const {
    return !state->items.empty();
}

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

} // namespace audio_player_plugin
