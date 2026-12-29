#include "../WebViewPage.hpp"

#include <gtk/gtk.h>
#include <gtk/gtkx.h>
#include <webkit2/webkit2.h>

#include <X11/extensions/XInput2.h>

#include <map>
#include <string>
#include <utility>

#include "../WebViewFailure.hpp"

namespace webview_plugin {

// A page of WebKitGTK in a plug of GTK 3, a child window of the X11 window of the app. GTK runs its signals on the default main context of GLib, which the frame thread of the engine dispatches once per frame, so every callback runs on the frame thread. The files of the package come from the scheme `haylen-webview`, which the default web context serves for every page of the process and which finds the page of a request on its view, and an asynchronous call holds a cancellable that the page cancels as it goes, so no callback reaches a page that is gone.
struct WebViewPage::State {
    static constexpr std::string_view kScheme = "haylen-webview";
    static constexpr std::string_view kPackageOrigin = "haylen-webview://app/";
    static constexpr const char* kChannel = "haylenWebView";
    static constexpr const char* kPageKey = "haylen-webview-page";

    std::uint64_t id = 0;
    WebViewSettings settings;
    std::unique_ptr<WebViewEvents> events;
    Window parent = 0;
    GtkWidget* plug = nullptr;
    WebKitWebView* web = nullptr;
    AtkObject* accessible = nullptr;
    GCancellable* cancellable = nullptr;
    std::map<int, WebKitURISchemeRequest*> waiting;
    int next = 0;
    // Whether the view takes the keyboard once its window shows, since the X server focuses no hidden window.
    bool awaitsFocus = false;

    State(std::uint64_t value, const WebViewSettings& given, std::unique_ptr<WebViewEvents> sink) : id(value), settings(given), events(std::move(sink)) {}

    // Starts GTK on X11 once for the process, unless another plugin did, without the locale of the person, since Lua formats its numbers with that of the process, and registers the scheme of the files of the package on the default web context once for the process.
    static void prepare() {
        if (gdk_display_get_default() == nullptr) {
            gdk_set_allowed_backends("x11");
            gtk_disable_setlocale();
            if (gtk_init_check(nullptr, nullptr) == FALSE) {
                throw WebViewFailure("GTK did not start on the X11 display of the app, which a web view of Linux needs.", "unsupported");
            }
        }
        WebKitWebContext* context = webkit_web_context_get_default();
        WebKitSecurityManager* security = webkit_web_context_get_security_manager(context);
        if (webkit_security_manager_uri_scheme_is_secure(security, kScheme.data()) == TRUE) {
            return;
        }
        webkit_web_context_register_uri_scheme(context, kScheme.data(), &State::requested, nullptr, nullptr);
        webkit_security_manager_register_uri_scheme_as_secure(security, kScheme.data());
        webkit_security_manager_register_uri_scheme_as_cors_enabled(security, kScheme.data());
    }

    void open(Window appWindow) {
        if (settings.transparent) {
            throw WebViewFailure("A web view shows no transparent background on Linux, where the X server paints the window of the view with its own pixels over the window of the app.", "unsupported");
        }
        prepare();

        WebKitUserContentManager* content = webkit_user_content_manager_new();
        WebKitUserScript* script = webkit_user_script_new(settings.script.c_str(), WEBKIT_USER_CONTENT_INJECT_TOP_FRAME, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, nullptr, nullptr);
        webkit_user_content_manager_add_script(content, script);
        webkit_user_script_unref(script);
        webkit_user_content_manager_register_script_message_handler(content, kChannel);
        g_signal_connect(content, "script-message-received::haylenWebView", G_CALLBACK(&State::received), this);

        web = WEBKIT_WEB_VIEW(webkit_web_view_new_with_user_content_manager(content));
        g_object_unref(content);
        g_object_set_data(G_OBJECT(web), kPageKey, this);
        cancellable = g_cancellable_new();
        g_signal_connect(web, "decide-policy", G_CALLBACK(&State::decide), this);
        g_signal_connect(web, "load-changed", G_CALLBACK(&State::loadChanged), this);
        g_signal_connect(web, "load-failed", G_CALLBACK(&State::loadFailed), this);
        g_signal_connect(web, "notify::uri", G_CALLBACK(&State::uriChanged), this);
        g_signal_connect(web, "notify::title", G_CALLBACK(&State::titleChanged), this);
        g_signal_connect(webkit_web_view_get_back_forward_list(web), "changed", G_CALLBACK(&State::historyChanged), this);

        parent = appWindow;
        plug = gtk_plug_new(parent);
        gtk_container_add(GTK_CONTAINER(plug), GTK_WIDGET(web));
        g_signal_connect(web, "button-press-event", G_CALLBACK(&State::pressed), this);
        g_signal_connect(plug, "map-event", G_CALLBACK(&State::mapped), this);
        g_signal_connect(plug, "focus", G_CALLBACK(&State::focusLeft), this);
        gtk_widget_add_events(plug, GDK_FOCUS_CHANGE_MASK);
        gtk_widget_show_all(plug);
        gdk_window_add_filter(gtk_widget_get_window(plug), &State::filtered, this);
        selectKeys(false);
        accessible = atk_plug_new();
        atk_plug_set_child(ATK_PLUG(accessible), gtk_widget_get_accessible(GTK_WIDGET(web)));

        events->send("attached", {{"view", id}});
        events->ready();
        load(settings.page);
    }

    // Moves the keyboard from the window of the app to the page. A plug waits for its embedder to hand it the focus and its keys, as XEMBED describes, while the window of the app embeds nothing, so the view takes the focus of the X server itself.
    void takeFocus() {
        GdkWindow* window = gtk_widget_get_window(plug);
        XWindowAttributes attributes{};
        XGetWindowAttributes(GDK_WINDOW_XDISPLAY(window), GDK_WINDOW_XID(window), &attributes);
        awaitsFocus = attributes.map_state != IsViewable;
        if (awaitsFocus) {
            return;
        }
        gtk_widget_grab_focus(GTK_WIDGET(web));
        XSetInputFocus(GDK_WINDOW_XDISPLAY(window), GDK_WINDOW_XID(window), RevertToParent, CurrentTime);
    }

    static gboolean pressed(GtkWidget*, GdkEventButton*, gpointer user) {
        static_cast<State*>(user)->takeFocus();
        return FALSE;
    }

    static gboolean mapped(GtkWidget*, GdkEventAny*, gpointer user) {
        auto* state = static_cast<State*>(user);
        if (state->awaitsFocus) {
            state->takeFocus();
        }
        return FALSE;
    }

    // Reads the focus of the plug from the X server, since GDK also counts the focus of the window of the app while the mouse is over the page. A change that a grab makes, such as the one of a menu of the page, gives the focus back when the grab ends.
    static GdkFilterReturn filtered(GdkXEvent* native, GdkEvent*, gpointer user) {
        const auto* event = static_cast<const XEvent*>(native);
        if (event->type != GenericEvent || (event->xcookie.evtype != XI_FocusIn && event->xcookie.evtype != XI_FocusOut)) {
            return GDK_FILTER_CONTINUE;
        }
        const auto* change = static_cast<const XIFocusInEvent*>(event->xcookie.data);
        const bool onPlug = change->detail == XINotifyAncestor || change->detail == XINotifyInferior || change->detail == XINotifyNonlinear;
        if (onPlug && change->mode != XINotifyGrab && change->mode != XINotifyUngrab) {
            static_cast<const State*>(user)->changeFocus(event->xcookie.evtype == XI_FocusIn);
        }
        return GDK_FILTER_CONTINUE;
    }

    // Hands the change to the window class of GTK, whose handler a plug replaces with one that drops it, so the page draws its caret and hears the keys as in any window.
    void changeFocus(bool focused) const {
        selectKeys(focused);
        const GtkWidgetClass* window = GTK_WIDGET_CLASS(g_type_class_peek(GTK_TYPE_WINDOW));
        GdkEvent* event = gdk_event_new(GDK_FOCUS_CHANGE);
        event->focus_change.window = GDK_WINDOW(g_object_ref(gtk_widget_get_window(plug)));
        event->focus_change.in = focused ? 1 : 0;
        if (focused) {
            window->focus_in_event(plug, &event->focus_change);
            events->focused();
        } else {
            window->focus_out_event(plug, &event->focus_change);
            events->blurred();
        }
        gdk_event_free(event);
    }

    // The X server gives the keys of a window to the window under the mouse inside it, so the page asks for keys only while it has the focus, and the app keeps its keys while the mouse is over the page.
    void selectKeys(bool selected) const {
        constexpr int kKeys = GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK;
        GdkWindow* window = gtk_widget_get_window(plug);
        const int others = gdk_window_get_events(window) & ~kKeys;
        gdk_window_set_events(window, static_cast<GdkEventMask>(selected ? others | kKeys : others));
    }

    // WebKitGTK moves the focus of the window that holds the page once Tab leaves the last control of the page or Shift and Tab leave its first, which gives the keyboard back to the window of the app.
    static gboolean focusLeft(GtkWidget* plug, GtkDirectionType direction, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        XSetInputFocus(GDK_WINDOW_XDISPLAY(gtk_widget_get_window(plug)), state->parent, RevertToParent, CurrentTime);
        state->events->focusLeft(direction != GTK_DIR_TAB_BACKWARD);
        return TRUE;
    }

    // Answers a request of a page for a file of the package through the Lua of the app.
    static void requested(WebKitURISchemeRequest* request, gpointer) {
        auto* found = static_cast<State*>(g_object_get_data(G_OBJECT(webkit_uri_scheme_request_get_web_view(request)), kPageKey));
        if (found == nullptr) {
            GError* error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "The web view of the request is gone.");
            webkit_uri_scheme_request_finish_error(request, error);
            g_error_free(error);
            return;
        }
        State& state = *found;
        state.next += 1;
        state.waiting[state.next] = WEBKIT_URI_SCHEME_REQUEST(g_object_ref(request));
        gchar* path = g_uri_unescape_string(webkit_uri_scheme_request_get_path(request), nullptr);
        const std::string text = path != nullptr ? path : "";
        g_free(path);
        state.events->send("fileRequested", {{"request", state.next}, {"path", text.starts_with('/') ? text.substr(1) : text}});
    }

    void respond(int request, int status, std::string_view type, const std::vector<std::byte>& bytes) {
        const auto found = waiting.find(request);
        if (found == waiting.end()) {
            return;
        }
        GBytes* body = g_bytes_new(bytes.data(), bytes.size());
        GInputStream* stream = g_memory_input_stream_new_from_bytes(body);
        WebKitURISchemeResponse* response = webkit_uri_scheme_response_new(stream, static_cast<gint64>(bytes.size()));
        webkit_uri_scheme_response_set_status(response, static_cast<guint>(status), nullptr);
        const std::string mediaType(type);
        webkit_uri_scheme_response_set_content_type(response, mediaType.c_str());
        webkit_uri_scheme_request_finish_with_response(found->second, response);
        g_object_unref(response);
        g_object_unref(stream);
        g_bytes_unref(body);
        g_object_unref(found->second);
        waiting.erase(found);
    }

    // Refuses an address outside the list and opens it in the browser of the system when the view asks for it.
    void block(const std::string& url) const {
        bool opened = false;
        if (settings.opensExternal) {
            opened = g_app_info_launch_default_for_uri(url.c_str(), nullptr, nullptr) == TRUE;
        }
        events->send("urlBlocked", {{"url", url}, {"opened", opened}});
    }

    // Decides every navigation of the view and of its frames by the list, and opens a link that asks for a new window in this view when the list allows it.
    static gboolean decide(WebKitWebView* view, WebKitPolicyDecision* decision, WebKitPolicyDecisionType type, gpointer user) {
        auto* state = static_cast<State*>(user);
        if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION && type != WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
            return FALSE;
        }
        WebKitNavigationAction* action = webkit_navigation_policy_decision_get_navigation_action(WEBKIT_NAVIGATION_POLICY_DECISION(decision));
        const std::string url = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
        const bool allowed = state->settings.allows(url, kPackageOrigin);
        if (allowed && type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) {
            webkit_policy_decision_use(decision);
            return TRUE;
        }
        webkit_policy_decision_ignore(decision);
        if (allowed) {
            webkit_web_view_load_uri(view, url.c_str());
            return TRUE;
        }
        state->block(url);
        return TRUE;
    }

    static void loadChanged(WebKitWebView* view, WebKitLoadEvent event, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* uri = webkit_web_view_get_uri(view);
        if (event == WEBKIT_LOAD_STARTED) {
            state->events->send("loadStarted", {{"url", uri != nullptr ? uri : ""}});
        } else if (event == WEBKIT_LOAD_FINISHED) {
            state->events->send("loaded", {{"url", uri != nullptr ? uri : ""}});
        }
    }

    static gboolean loadFailed(WebKitWebView*, WebKitLoadEvent, gchar* uri, GError* error, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const bool cancelled = g_error_matches(error, WEBKIT_NETWORK_ERROR, WEBKIT_NETWORK_ERROR_CANCELLED) == TRUE;
        state->events->send("loadFailed", {{"url", uri != nullptr ? uri : ""}, {"code", cancelled ? "cancelled" : "loadFailed"}, {"message", error->message}});
        return FALSE;
    }

    static void uriChanged(WebKitWebView* view, GParamSpec*, gpointer user) {
        const char* uri = webkit_web_view_get_uri(view);
        static_cast<const State*>(user)->events->send("urlChanged", {{"url", uri != nullptr ? uri : ""}});
    }

    static void titleChanged(WebKitWebView* view, GParamSpec*, gpointer user) {
        const char* title = webkit_web_view_get_title(view);
        static_cast<const State*>(user)->events->send("titleChanged", {{"title", title != nullptr ? title : ""}});
    }

    static void historyChanged(WebKitBackForwardList*, WebKitBackForwardListItem*, gpointer, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        state->events->send("navigation", {{"canGoBack", webkit_web_view_can_go_back(state->web) == TRUE}, {"canGoForward", webkit_web_view_can_go_forward(state->web) == TRUE}});
    }

    // Takes the messages of a page that the list allows. WebKitGTK tells no frame of a message, so a frame inside an allowed page reaches the app too.
    static void received(WebKitUserContentManager*, WebKitJavascriptResult* result, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* uri = webkit_web_view_get_uri(state->web);
        const std::string url = uri != nullptr ? uri : "";
        JSCValue* value = webkit_javascript_result_get_js_value(result);
        if (!state->settings.allows(url, kPackageOrigin) || jsc_value_is_string(value) == FALSE) {
            return;
        }
        gchar* text = jsc_value_to_string(value);
        state->events->send("message", {{"text", text}, {"url", url}});
        g_free(text);
    }

    void load(const nlohmann::json& page) {
        if (page.contains("file")) {
            const std::string url = std::string(kPackageOrigin) + page["file"].get<std::string>();
            webkit_web_view_load_uri(web, url.c_str());
            return;
        }
        if (page.contains("html")) {
            const std::string base = page.value("base", std::string());
            const std::string url = std::string(kPackageOrigin) + (base.empty() ? "" : base + "/");
            webkit_web_view_load_html(web, page["html"].get<std::string>().c_str(), url.c_str());
            return;
        }
        webkit_web_view_load_uri(web, page.value("url", std::string("about:blank")).c_str());
    }

    void close() {
        g_cancellable_cancel(cancellable);
        g_object_unref(cancellable);
        for (const auto& entry : waiting) {
            GError* error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED, "The web view went away.");
            webkit_uri_scheme_request_finish_error(entry.second, error);
            g_error_free(error);
            g_object_unref(entry.second);
        }
        waiting.clear();
        g_signal_handlers_disconnect_by_data(web, this);
        g_signal_handlers_disconnect_by_data(plug, this);
        gdk_window_remove_filter(gtk_widget_get_window(plug), &State::filtered, this);
        g_signal_handlers_disconnect_by_data(webkit_web_view_get_back_forward_list(web), this);
        g_signal_handlers_disconnect_by_data(webkit_web_view_get_user_content_manager(web), this);
        g_object_set_data(G_OBJECT(web), kPageKey, nullptr);
        g_object_unref(accessible);
        gtk_widget_destroy(plug);
    }

    // Answers a script that WebKitGTK ran, unless the page went away meanwhile, which cancels the call.
    static void evaluated(GObject* source, GAsyncResult* result, gpointer user) {
        auto* done = static_cast<Done*>(user);
        GError* error = nullptr;
        JSCValue* value = webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(source), result, &error);
        if (value == nullptr) {
            (*done)(false, error->message);
            g_error_free(error);
        } else {
            gchar* text = jsc_value_to_string(value);
            (*done)(true, text);
            g_free(text);
            g_object_unref(value);
        }
        delete done;
    }

    static void cleared(GObject* source, GAsyncResult* result, gpointer user) {
        auto* done = static_cast<Done*>(user);
        GError* error = nullptr;
        if (webkit_website_data_manager_clear_finish(WEBKIT_WEBSITE_DATA_MANAGER(source), result, &error) == FALSE) {
            (*done)(false, error->message);
            g_error_free(error);
        } else {
            (*done)(true, {});
        }
        delete done;
    }
};

WebViewPage::WebViewPage(std::uint64_t id, const WebViewSettings& settings, std::uint64_t parent, std::unique_ptr<WebViewEvents> events) : state(std::make_shared<State>(id, settings, std::move(events))) {
    state->open(static_cast<Window>(parent));
}

WebViewPage::~WebViewPage() {
    if (state->web != nullptr) {
        state->close();
    }
}

std::uint64_t WebViewPage::getWindow() const {
    return gdk_x11_window_get_xid(gtk_widget_get_window(state->plug));
}

std::string WebViewPage::getAccessible() const {
    gchar* id = atk_plug_get_id(ATK_PLUG(state->accessible));
    std::string result = id != nullptr ? id : "";
    g_free(id);
    return result;
}

void WebViewPage::setParams(const WebViewSettings& settings) {
    state->settings = settings;
}

void WebViewPage::setVisible(bool visible) {
    gtk_widget_set_visible(state->plug, visible ? TRUE : FALSE);
}

void WebViewPage::focus(bool) {
    state->takeFocus();
}

void WebViewPage::load(const nlohmann::json& page) {
    state->load(page);
}

void WebViewPage::goBack() {
    webkit_web_view_go_back(state->web);
}

void WebViewPage::goForward() {
    webkit_web_view_go_forward(state->web);
}

void WebViewPage::reload() {
    webkit_web_view_reload(state->web);
}

void WebViewPage::stopLoading() {
    webkit_web_view_stop_loading(state->web);
}

void WebViewPage::post(std::string_view text) {
    const std::string script = "window.haylen && window.haylen.deliver(" + WebViewSettings::literal(text) + ")";
    webkit_web_view_evaluate_javascript(state->web, script.c_str(), -1, nullptr, nullptr, state->cancellable, nullptr, nullptr);
}

void WebViewPage::evaluate(std::string_view script, Done done) {
    const std::string text(script);
    webkit_web_view_evaluate_javascript(state->web, text.c_str(), -1, nullptr, nullptr, state->cancellable, &State::evaluated, new Done(std::move(done)));
}

void WebViewPage::respond(int request, int status, std::string_view type, std::vector<std::byte> bytes) {
    state->respond(request, status, type, bytes);
}

// WebKitGTK keeps the data of every page of the default context in one manager, which clears it without a view.
void WebViewPage::clearData(const Kinds& kinds, const std::string&, std::uint64_t, Done done) {
    State::prepare();
    int types = 0;
    types |= kinds.cookies ? WEBKIT_WEBSITE_DATA_COOKIES : 0;
    types |= kinds.cache ? WEBKIT_WEBSITE_DATA_MEMORY_CACHE | WEBKIT_WEBSITE_DATA_DISK_CACHE : 0;
    types |= kinds.storage ? WEBKIT_WEBSITE_DATA_LOCAL_STORAGE | WEBKIT_WEBSITE_DATA_SESSION_STORAGE | WEBKIT_WEBSITE_DATA_INDEXEDDB_DATABASES | WEBKIT_WEBSITE_DATA_SERVICE_WORKER_REGISTRATIONS : 0;
    WebKitWebsiteDataManager* manager = webkit_web_context_get_website_data_manager(webkit_web_context_get_default());
    // The manager makes its store with the first page or the first setting read from it, and clearing it before that ends the process.
    static_cast<void>(webkit_website_data_manager_get_itp_enabled(manager));
    webkit_website_data_manager_clear(manager, static_cast<WebKitWebsiteDataTypes>(types), 0, nullptr, &State::cleared, new Done(std::move(done)));
}

} // namespace webview_plugin
