#include "../SystemPlayer.hpp"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../AudioPlayerFailure.hpp"

namespace audio_player_plugin {

// The MPRIS interface of the app on the session bus, which the media controls of GNOME, KDE Plasma and the other desktops, the media keys and the buttons of headsets reach. It shows what the mixer of the app plays, as the Lua API tells it with `showMixer`, and sends every call of a controller to the app as a command. Linux has no player that every desktop ships, so the mixer plays every item there, and the methods of the queue of the platform answer `unsupported`. Each player has a connection of its own to the bus, since a connection holds one player at the path that MPRIS gives, so an embedded app shows next to the app around it and the end of the player takes it out of the controls. GDBus runs its callbacks on the default main context of GLib, which the frame thread of the engine dispatches once per frame.
struct SystemPlayer::State : std::enable_shared_from_this<State> {
    using Json = nlohmann::json;

    static constexpr const char* kPath = "/org/mpris/MediaPlayer2";
    static constexpr const char* kRoot = "org.mpris.MediaPlayer2";
    static constexpr const char* kPlayer = "org.mpris.MediaPlayer2.Player";
    static constexpr double kMicroseconds = 1000000.0;

    static constexpr const char* kInterface = R"(<node>
  <interface name="org.mpris.MediaPlayer2">
    <method name="Raise"/>
    <method name="Quit"/>
    <property name="CanQuit" type="b" access="read"/>
    <property name="CanRaise" type="b" access="read"/>
    <property name="HasTrackList" type="b" access="read"/>
    <property name="Identity" type="s" access="read"/>
    <property name="SupportedUriSchemes" type="as" access="read"/>
    <property name="SupportedMimeTypes" type="as" access="read"/>
  </interface>
  <interface name="org.mpris.MediaPlayer2.Player">
    <method name="Next"/>
    <method name="Previous"/>
    <method name="Pause"/>
    <method name="PlayPause"/>
    <method name="Stop"/>
    <method name="Play"/>
    <method name="Seek"><arg direction="in" name="Offset" type="x"/></method>
    <method name="SetPosition"><arg direction="in" name="TrackId" type="o"/><arg direction="in" name="Position" type="x"/></method>
    <method name="OpenUri"><arg direction="in" name="Uri" type="s"/></method>
    <signal name="Seeked"><arg name="Position" type="x"/></signal>
    <property name="PlaybackStatus" type="s" access="read"/>
    <property name="LoopStatus" type="s" access="readwrite"/>
    <property name="Rate" type="d" access="readwrite"/>
    <property name="Shuffle" type="b" access="readwrite"/>
    <property name="Metadata" type="a{sv}" access="read"/>
    <property name="Volume" type="d" access="read"/>
    <property name="Position" type="x" access="read"/>
    <property name="MinimumRate" type="d" access="read"/>
    <property name="MaximumRate" type="d" access="read"/>
    <property name="CanGoNext" type="b" access="read"/>
    <property name="CanGoPrevious" type="b" access="read"/>
    <property name="CanPlay" type="b" access="read"/>
    <property name="CanPause" type="b" access="read"/>
    <property name="CanSeek" type="b" access="read"/>
    <property name="CanControl" type="b" access="read"/>
  </interface>
</node>)";

    static const GDBusInterfaceVTable kVTable;

    explicit State(AudioPlayerBridge value) : bridge(std::move(value)), instance(std::to_string(getpid()) + "_" + std::to_string(g_random_int())) {}
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    ~State() {
        dropArtwork();
        if (connection == nullptr) {
            return;
        }
        g_bus_unown_name(ownership);
        for (const guint object : objects) {
            g_dbus_connection_unregister_object(connection, object);
        }
        g_dbus_connection_close(connection, nullptr, nullptr, nullptr);
        g_object_unref(connection);
    }

    AudioPlayerBridge bridge;
    // The part of the name on the bus and of the file of the artwork that belongs to this player alone.
    std::string instance;
    std::unique_ptr<GDBusNodeInfo, decltype(&g_dbus_node_info_unref)> node{nullptr, &g_dbus_node_info_unref};
    GDBusConnection* connection = nullptr;
    std::vector<guint> objects;
    guint ownership = 0;
    bool connecting = false;
    Json shown = Json::object();
    Json item;
    std::string artworkPath;

    // The name of the app on the bus, from the name of its program, with the instance of the player so two copies of the app both show.
    [[nodiscard]] std::string busName() const {
        std::string name = g_get_prgname() != nullptr ? g_get_prgname() : "haylen";
        std::ranges::replace_if(name, [](char letter) { return !g_ascii_isalnum(letter) && letter != '_'; }, '_');
        if (name.empty() || g_ascii_isdigit(name.front())) {
            name.insert(0, "app_");
        }
        return std::string(kRoot) + "." + name + ".instance" + instance;
    }

    // The interface goes on the bus the first time the mixer shows what plays, so an app that never plays shows nothing. A thread of GLib opens the connection, since the bus may answer slowly, and the player may end before it does.
    void publish() {
        if (connecting) {
            return;
        }
        connecting = true;
        node.reset(g_dbus_node_info_new_for_xml(kInterface, nullptr));
        GTask* task = g_task_new(nullptr, nullptr, &State::connected, new std::weak_ptr<State>(weak_from_this()));
        g_task_run_in_thread(task, &State::connect);
        g_object_unref(task);
    }

    static void connect(GTask* task, gpointer, gpointer, GCancellable*) {
        constexpr auto kFlags = static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION);
        GError* error = nullptr;
        gchar* address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, nullptr, &error);
        GDBusConnection* made = address != nullptr ? g_dbus_connection_new_for_address_sync(address, kFlags, nullptr, nullptr, &error) : nullptr;
        g_free(address);
        if (made == nullptr) {
            g_task_return_error(task, error);
            return;
        }
        g_task_return_pointer(task, made, &g_object_unref);
    }

    // A session without a bus has no media controls, so the mixer plays on without them there.
    static void connected(GObject*, GAsyncResult* result, gpointer user) {
        const std::unique_ptr<std::weak_ptr<State>> waiting(static_cast<std::weak_ptr<State>*>(user));
        auto* made = static_cast<GDBusConnection*>(g_task_propagate_pointer(G_TASK(result), nullptr));
        if (made == nullptr) {
            return;
        }
        if (const std::shared_ptr<State> state = waiting->lock()) {
            state->join(made);
            return;
        }
        g_dbus_connection_close(made, nullptr, nullptr, nullptr);
        g_object_unref(made);
    }

    // The objects come before the name, since a controller reads them as soon as it hears of the name.
    void join(GDBusConnection* made) {
        connection = made;
        for (GDBusInterfaceInfo** interface = node->interfaces; *interface != nullptr; ++interface) {
            objects.push_back(g_dbus_connection_register_object(connection, kPath, *interface, &kVTable, this, nullptr, nullptr));
        }
        const std::string name = busName();
        ownership = g_bus_own_name_on_connection(connection, name.c_str(), G_BUS_NAME_OWNER_FLAGS_NONE, nullptr, nullptr, nullptr, nullptr);
    }

    void command(Json payload, const char* name) const {
        payload["command"] = name;
        bridge.emit("command", payload);
    }

    [[nodiscard]] double position() const {
        return shown.value("position", 0.0);
    }

    static void call(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method, GVariant* parameters, GDBusMethodInvocation* invocation, gpointer self) {
        const auto* state = static_cast<const State*>(self);
        const std::string name = method;
        if (name == "Next") {
            state->command({}, "next");
        } else if (name == "Previous") {
            state->command({}, "previous");
        } else if (name == "Pause") {
            state->command({}, "pause");
        } else if (name == "PlayPause") {
            state->command({}, "togglePlayPause");
        } else if (name == "Stop") {
            state->command({}, "stop");
        } else if (name == "Play") {
            state->command({}, "play");
        } else if (name == "Seek") {
            gint64 offset = 0;
            g_variant_get(parameters, "(x)", &offset);
            state->command({{"position", std::max(0.0, state->position() + static_cast<double>(offset) / kMicroseconds)}}, "seek");
        } else if (name == "SetPosition") {
            const gchar* track = nullptr;
            gint64 target = 0;
            g_variant_get(parameters, "(&ox)", &track, &target);
            state->command({{"position", static_cast<double>(target) / kMicroseconds}}, "seek");
        } else {
            g_dbus_method_invocation_return_dbus_error(invocation, "org.mpris.MediaPlayer2.Error.NotSupported", "The app does not take this call.");
            return;
        }
        g_dbus_method_invocation_return_value(invocation, nullptr);
    }

    static GVariant* read(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* property, GError**, gpointer self) {
        const auto* state = static_cast<const State*>(self);
        return state->property(property);
    }

    // A controller that sets the loop, the rate or the shuffle sends the command, and the property changes once the Lua API shows the new state.
    static gboolean write(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* property, GVariant* value, GError**, gpointer self) {
        const auto* state = static_cast<const State*>(self);
        const std::string name = property;
        if (name == "LoopStatus") {
            const std::string loop = g_variant_get_string(value, nullptr);
            state->command({{"repeat", loop == "Track" ? "one" : loop == "Playlist" ? "all" : "off"}}, "setRepeat");
        } else if (name == "Rate") {
            state->command({{"rate", std::clamp(g_variant_get_double(value), 0.25, 4.0)}}, "setRate");
        } else if (name == "Shuffle") {
            state->command({{"shuffle", g_variant_get_boolean(value) != FALSE}}, "setShuffle");
        }
        return TRUE;
    }

    [[nodiscard]] GVariant* property(const std::string& name) const {
        const std::string playback = shown.value("state", std::string("idle"));
        const bool active = !item.is_null() && playback != "idle";
        if (name == "CanQuit" || name == "CanRaise" || name == "HasTrackList") {
            return g_variant_new_boolean(FALSE);
        }
        if (name == "Identity") {
            return g_variant_new_string(g_get_application_name() != nullptr ? g_get_application_name() : "Haylen App");
        }
        if (name == "SupportedUriSchemes" || name == "SupportedMimeTypes") {
            return g_variant_new_strv(nullptr, 0);
        }
        if (name == "PlaybackStatus") {
            return g_variant_new_string(playback == "playing" ? "Playing" : playback == "paused" ? "Paused" : "Stopped");
        }
        if (name == "LoopStatus") {
            const std::string mode = shown.value("repeat", std::string("off"));
            return g_variant_new_string(mode == "one" ? "Track" : mode == "all" ? "Playlist" : "None");
        }
        if (name == "Rate") {
            return g_variant_new_double(shown.value("rate", 1.0));
        }
        if (name == "Shuffle") {
            return g_variant_new_boolean(shown.value("shuffle", false) ? TRUE : FALSE);
        }
        if (name == "Metadata") {
            return metadata();
        }
        if (name == "Volume") {
            return g_variant_new_double(1.0);
        }
        if (name == "Position") {
            return g_variant_new_int64(std::llround(position() * kMicroseconds));
        }
        if (name == "MinimumRate") {
            return g_variant_new_double(0.25);
        }
        if (name == "MaximumRate") {
            return g_variant_new_double(4.0);
        }
        if (name == "CanSeek") {
            return g_variant_new_boolean(active && shown.value("duration", 0.0) > 0.0 ? TRUE : FALSE);
        }
        return g_variant_new_boolean(active ? TRUE : FALSE);
    }

    // The track id names the place of the item in the queue, since MPRIS asks for an object path.
    [[nodiscard]] GVariant* metadata() const {
        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sv}"));
        if (item.is_null()) {
            g_variant_builder_add(&builder, "{sv}", "mpris:trackid", g_variant_new_object_path("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
            return g_variant_builder_end(&builder);
        }

        const std::string track = "/app/haylen/AudioPlayer/Track" + std::to_string(shown.value("index", 0));
        g_variant_builder_add(&builder, "{sv}", "mpris:trackid", g_variant_new_object_path(track.c_str()));
        g_variant_builder_add(&builder, "{sv}", "xesam:title", g_variant_new_string(item.value("title", std::string()).c_str()));
        const std::string artist = item.value("artist", std::string());
        const gchar* artists[] = {artist.c_str(), nullptr};
        g_variant_builder_add(&builder, "{sv}", "xesam:artist", g_variant_new_strv(artists, artist.empty() ? 0 : 1));
        g_variant_builder_add(&builder, "{sv}", "xesam:album", g_variant_new_string(item.value("album", std::string()).c_str()));
        const double total = shown.value("duration", 0.0);
        if (total > 0.0) {
            g_variant_builder_add(&builder, "{sv}", "mpris:length", g_variant_new_int64(std::llround(total * kMicroseconds)));
        }
        const std::string artwork = !artworkPath.empty() ? "file://" + artworkPath : item.value("artworkUrl", std::string());
        if (!artwork.empty()) {
            g_variant_builder_add(&builder, "{sv}", "mpris:artUrl", g_variant_new_string(artwork.c_str()));
        }
        return g_variant_builder_end(&builder);
    }

    // MPRIS reads artwork only from an address, so the bytes of an artwork go into a file of the cache of the user that the plugin replaces with each item.
    void keepArtwork(const Json& fields, std::span<const HaylenBytes> buffers) {
        const std::vector<std::byte> bytes = AudioPlayerBridge::readBytes(fields.value("artwork", Json()), buffers);
        if (bytes.empty()) {
            dropArtwork();
            return;
        }
        const std::string folder = std::string(g_get_user_cache_dir()) + "/" + (g_get_prgname() != nullptr ? g_get_prgname() : "haylen");
        g_mkdir_with_parents(folder.c_str(), 0700);
        artworkPath = folder + "/audio-player-artwork-" + instance;
        if (g_file_set_contents(artworkPath.c_str(), reinterpret_cast<const gchar*>(bytes.data()), static_cast<gssize>(bytes.size()), nullptr) == FALSE) {
            artworkPath.clear();
        }
    }

    void dropArtwork() {
        if (!artworkPath.empty()) {
            g_unlink(artworkPath.c_str());
            artworkPath.clear();
        }
    }

    // Tells the controllers every property of the player that changed, and the seek of a position that moved.
    void announce(double previousPosition) const {
        if (connection == nullptr) {
            return;
        }
        GVariantBuilder changed;
        g_variant_builder_init(&changed, G_VARIANT_TYPE("a{sv}"));
        for (const char* name : {"PlaybackStatus", "LoopStatus", "Rate", "Shuffle", "Metadata", "CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"}) {
            g_variant_builder_add(&changed, "{sv}", name, property(name));
        }
        g_dbus_connection_emit_signal(connection, nullptr, kPath, "org.freedesktop.DBus.Properties", "PropertiesChanged", g_variant_new("(sa{sv}as)", kPlayer, &changed, nullptr), nullptr);
        if (std::abs(position() - previousPosition) > 1.0) {
            g_dbus_connection_emit_signal(connection, nullptr, kPath, kPlayer, "Seeked", g_variant_new("(x)", std::llround(position() * kMicroseconds)), nullptr);
        }
    }

    void showMixer(const Json& params, std::span<const HaylenBytes> buffers) {
        publish();
        const double previousPosition = position();
        const auto found = params.find("item");
        if (found != params.end()) {
            keepArtwork(*found, buffers);
            item = *found;
            item.erase("artwork");
        }
        shown = params;
        announce(previousPosition);
    }

    void hideMixer() {
        dropArtwork();
        item = nullptr;
        shown = Json::object();
        announce(position());
    }
};

const GDBusInterfaceVTable SystemPlayer::State::kVTable{&State::call, &State::read, &State::write, {}};

SystemPlayer::SystemPlayer(AudioPlayerBridge value) : state(std::make_shared<State>(std::move(value))) {}

SystemPlayer::~SystemPlayer() = default;

void SystemPlayer::setBridge(const AudioPlayerBridge& value) {
    state->bridge = value;
}

// The controls show the mixer of the app, which ends with the app.
bool SystemPlayer::outlivesApp() const {
    return false;
}

nlohmann::json SystemPlayer::handle(std::string_view method, const nlohmann::json& params, std::span<const HaylenBytes> buffers) {
    if (method == "attach") {
        return {{"library", false}, {"items", nlohmann::json::array()}, {"status", {{"state", "idle"}, {"index", -1}}}};
    }
    if (method == "showMixer") {
        state->showMixer(params, buffers);
        return nullptr;
    }
    if (method == "hideMixer") {
        state->hideMixer();
        return nullptr;
    }
    throw AudioPlayerFailure("Linux has no player of the system for remote items, so the mixer of the app plays every item there.", "unsupported");
}

} // namespace audio_player_plugin
