#include "../WebViewPage.hpp"

#include <X11/extensions/XInput2.h>

#include <map>
#include <string>
#include <utility>

#include "../WebViewFailure.hpp"
#include "WebKitLibrary.hpp"

namespace webview_plugin {

// A page of WebKitGTK in a plug of GTK 3, a child window of the X11 window of the app. GTK runs its signals on the default main context of GLib, which the frame thread of the engine dispatches once per frame, so every callback runs on the frame thread. The files of the package come from the scheme `haylen-webview`, which the default web context serves for every page of the process and which finds the page of a request on its view, and an asynchronous call holds a cancellable that the page cancels as it goes, so no callback reaches a page that is gone.
struct WebViewPage::State {
    static constexpr std::string_view kScheme = "haylen-webview";
    static constexpr std::string_view kPackageOrigin = "haylen-webview://app/";
    static constexpr const char* kChannel = "haylenWebView";
    static constexpr const char* kPageKey = "haylen-webview-page";

    using Library = std::shared_ptr<const WebKitLibrary>;

    // What an asynchronous call of WebKitGTK answers to, which outlives the page.
    struct Pending {
        Library library;
        Done done;
    };

    std::uint64_t id = 0;
    WebViewSettings settings;
    std::unique_ptr<WebViewEvents> events;
    Library library = std::make_shared<const WebKitLibrary>();
    Window parent = 0;
    WebKitLibrary::Widget* plug = nullptr;
    WebKitLibrary::Widget* web = nullptr;
    WebKitLibrary::Accessible* accessible = nullptr;
    GCancellable* cancellable = nullptr;
    std::map<int, WebKitLibrary::FileRequest*> waiting;
    int next = 0;
    // Whether the view takes the keyboard once its window shows, since the X server focuses no hidden window.
    bool awaitsFocus = false;

    State(std::uint64_t value, const WebViewSettings& given, std::unique_ptr<WebViewEvents> sink) : id(value), settings(given), events(std::move(sink)) {}

    // Starts GTK on X11 once for the process, unless another plugin did, without the locale of the person, since Lua formats its numbers with that of the process, and registers the scheme of the files of the package on the default web context once for the process.
    static void prepare(const Library& functions) {
        if (functions->gdkDisplayGetDefault() == nullptr) {
            functions->gdkSetAllowedBackends("x11");
            functions->gtkDisableSetlocale();
            if (functions->gtkInitCheck(nullptr, nullptr) == FALSE) {
                throw WebViewFailure("GTK did not start on the X11 display of the app, which a web view of Linux needs.", "unsupported");
            }
        }
        WebKitLibrary::Context* context = functions->webkitWebContextGetDefault();
        WebKitLibrary::SecurityManager* security = functions->webkitWebContextGetSecurityManager(context);
        if (functions->webkitSecurityManagerUriSchemeIsSecure(security, kScheme.data()) == TRUE) {
            return;
        }
        functions->webkitWebContextRegisterUriScheme(context, kScheme.data(), &State::requested, new Library(functions), &State::released);
        functions->webkitSecurityManagerRegisterUriSchemeAsSecure(security, kScheme.data());
        functions->webkitSecurityManagerRegisterUriSchemeAsCorsEnabled(security, kScheme.data());
    }

    void open(Window appWindow) {
        if (settings.transparent) {
            throw WebViewFailure("A web view shows no transparent background on Linux, where the X server paints the window of the view with its own pixels over the window of the app.", "unsupported");
        }
        prepare(library);

        WebKitLibrary::ContentManager* content = library->webkitUserContentManagerNew();
        WebKitLibrary::UserScript* script = library->webkitUserScriptNew(settings.script.c_str(), WebKitLibrary::kTopFrame, WebKitLibrary::kDocumentStart, nullptr, nullptr);
        library->webkitUserContentManagerAddScript(content, script);
        library->webkitUserScriptUnref(script);
        library->webkitUserContentManagerRegisterScriptMessageHandler(content, kChannel);
        g_signal_connect(content, "script-message-received::haylenWebView", G_CALLBACK(&State::received), this);

        web = library->webkitWebViewNewWithUserContentManager(content);
        g_object_unref(content);
        g_object_set_data(G_OBJECT(web), kPageKey, this);
        cancellable = g_cancellable_new();
        g_signal_connect(web, "decide-policy", G_CALLBACK(&State::decide), this);
        g_signal_connect(web, "load-changed", G_CALLBACK(&State::loadChanged), this);
        g_signal_connect(web, "load-failed", G_CALLBACK(&State::loadFailed), this);
        g_signal_connect(web, "notify::uri", G_CALLBACK(&State::uriChanged), this);
        g_signal_connect(web, "notify::title", G_CALLBACK(&State::titleChanged), this);
        g_signal_connect(library->webkitWebViewGetBackForwardList(web), "changed", G_CALLBACK(&State::historyChanged), this);

        parent = appWindow;
        plug = library->gtkPlugNew(parent);
        library->gtkContainerAdd(plug, web);
        g_signal_connect(web, "button-press-event", G_CALLBACK(&State::pressed), this);
        g_signal_connect(plug, "map-event", G_CALLBACK(&State::mapped), this);
        g_signal_connect(plug, "focus", G_CALLBACK(&State::focusLeft), this);
        library->gtkWidgetAddEvents(plug, WebKitLibrary::kFocusChanges);
        library->gtkWidgetShowAll(plug);
        library->gdkWindowAddFilter(library->gtkWidgetGetWindow(plug), &State::filtered, this);
        selectKeys(false);
        accessible = library->atkPlugNew();
        library->atkPlugSetChild(accessible, library->gtkWidgetGetAccessible(web));

        events->send("attached", {{"view", id}});
        events->ready();
        load(settings.page);
    }

    // Moves the keyboard from the window of the app to the page. A plug waits for its embedder to hand it the focus and its keys, as XEMBED describes, while the window of the app embeds nothing, so the view takes the focus of the X server itself.
    void takeFocus() {
        WebKitLibrary::Window* window = library->gtkWidgetGetWindow(plug);
        XWindowAttributes attributes{};
        Display* display = library->gdkX11DisplayGetXdisplay(library->gdkWindowGetDisplay(window));
        const Window xid = library->gdkX11WindowGetXid(window);
        XGetWindowAttributes(display, xid, &attributes);
        awaitsFocus = attributes.map_state != IsViewable;
        if (awaitsFocus) {
            return;
        }
        library->gtkWidgetGrabFocus(web);
        XSetInputFocus(display, xid, RevertToParent, CurrentTime);
    }

    static gboolean pressed(WebKitLibrary::Widget*, void*, gpointer user) {
        static_cast<State*>(user)->takeFocus();
        return FALSE;
    }

    static gboolean mapped(WebKitLibrary::Widget*, void*, gpointer user) {
        auto* state = static_cast<State*>(user);
        if (state->awaitsFocus) {
            state->takeFocus();
        }
        return FALSE;
    }

    // Reads the focus of the plug from the X server, since GDK also counts the focus of the window of the app while the mouse is over the page. A change that a grab makes, such as the one of a menu of the page, gives the focus back when the grab ends.
    static int filtered(void* native, void*, gpointer user) {
        const auto* event = static_cast<const XEvent*>(native);
        if (event->type != GenericEvent || (event->xcookie.evtype != XI_FocusIn && event->xcookie.evtype != XI_FocusOut)) {
            return WebKitLibrary::kContinue;
        }
        const auto* change = static_cast<const XIFocusInEvent*>(event->xcookie.data);
        const bool onPlug = change->detail == XINotifyAncestor || change->detail == XINotifyInferior || change->detail == XINotifyNonlinear;
        if (onPlug && change->mode != XINotifyGrab && change->mode != XINotifyUngrab) {
            static_cast<const State*>(user)->changeFocus(event->xcookie.evtype == XI_FocusIn);
        }
        return WebKitLibrary::kContinue;
    }

    // Hands the change to the window class of GTK, whose handler a plug replaces with one that drops it, so the page draws its caret and hears the keys as in any window.
    void changeFocus(bool focused) const {
        selectKeys(focused);
        const auto* window = static_cast<const WebKitLibrary::WidgetClass*>(g_type_class_peek(library->gtkWindowGetType()));
        WebKitLibrary::FocusEvent* event = library->gdkEventNew(WebKitLibrary::kFocusChange);
        event->window = static_cast<WebKitLibrary::Window*>(g_object_ref(library->gtkWidgetGetWindow(plug)));
        event->focused = focused ? 1 : 0;
        if (focused) {
            window->focusIn(plug, event);
            events->focused();
        } else {
            window->focusOut(plug, event);
            events->blurred();
        }
        library->gdkEventFree(event);
    }

    // The X server gives the keys of a window to the window under the mouse inside it, so the page asks for keys only while it has the focus, and the app keeps its keys while the mouse is over the page.
    void selectKeys(bool selected) const {
        constexpr int kKeys = WebKitLibrary::kKeyPresses | WebKitLibrary::kKeyReleases;
        WebKitLibrary::Window* window = library->gtkWidgetGetWindow(plug);
        const int others = library->gdkWindowGetEvents(window) & ~kKeys;
        library->gdkWindowSetEvents(window, selected ? others | kKeys : others);
    }

    // WebKitGTK moves the focus of the window that holds the page once Tab leaves the last control of the page or Shift and Tab leave its first, which gives the keyboard back to the window of the app.
    static gboolean focusLeft(WebKitLibrary::Widget* plug, int direction, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const WebKitLibrary& functions = *state->library;
        XSetInputFocus(functions.gdkX11DisplayGetXdisplay(functions.gdkWindowGetDisplay(functions.gtkWidgetGetWindow(plug))), state->parent, RevertToParent, CurrentTime);
        state->events->focusLeft(direction != WebKitLibrary::kTabBackward);
        return TRUE;
    }

    // Lets go of the functions that the scheme of the files of the package holds, once the web context drops the scheme.
    static void released(gpointer user) {
        delete static_cast<Library*>(user);
    }

    // Answers a request of a page for a file of the package through the Lua of the app.
    static void requested(WebKitLibrary::FileRequest* request, gpointer user) {
        const WebKitLibrary* functions = static_cast<const Library*>(user)->get();
        auto* found = static_cast<State*>(g_object_get_data(G_OBJECT(functions->webkitUriSchemeRequestGetWebView(request)), kPageKey));
        if (found == nullptr) {
            GError* error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "The web view of the request is gone.");
            functions->webkitUriSchemeRequestFinishError(request, error);
            g_error_free(error);
            return;
        }
        State& state = *found;
        state.next += 1;
        state.waiting[state.next] = static_cast<WebKitLibrary::FileRequest*>(g_object_ref(request));
        gchar* path = g_uri_unescape_string(functions->webkitUriSchemeRequestGetPath(request), nullptr);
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
        WebKitLibrary::FileResponse* response = library->webkitUriSchemeResponseNew(stream, static_cast<gint64>(bytes.size()));
        library->webkitUriSchemeResponseSetStatus(response, static_cast<guint>(status), nullptr);
        const std::string mediaType(type);
        library->webkitUriSchemeResponseSetContentType(response, mediaType.c_str());
        library->webkitUriSchemeRequestFinishWithResponse(found->second, response);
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
    static gboolean decide(WebKitLibrary::Widget* view, WebKitLibrary::PolicyDecision* decision, int type, gpointer user) {
        auto* state = static_cast<State*>(user);
        if (type != WebKitLibrary::kNavigation && type != WebKitLibrary::kNewWindow) {
            return FALSE;
        }
        WebKitLibrary::NavigationAction* action = state->library->webkitNavigationPolicyDecisionGetNavigationAction(decision);
        const std::string url = state->library->webkitUriRequestGetUri(state->library->webkitNavigationActionGetRequest(action));
        const bool allowed = state->settings.allows(url, kPackageOrigin);
        if (allowed && type == WebKitLibrary::kNavigation) {
            state->library->webkitPolicyDecisionUse(decision);
            return TRUE;
        }
        state->library->webkitPolicyDecisionIgnore(decision);
        if (allowed) {
            state->library->webkitWebViewLoadUri(view, url.c_str());
            return TRUE;
        }
        state->block(url);
        return TRUE;
    }

    static void loadChanged(WebKitLibrary::Widget* view, int event, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* uri = state->library->webkitWebViewGetUri(view);
        if (event == WebKitLibrary::kLoadStarted) {
            state->events->send("loadStarted", {{"url", uri != nullptr ? uri : ""}});
        } else if (event == WebKitLibrary::kLoadFinished) {
            state->events->send("loaded", {{"url", uri != nullptr ? uri : ""}});
        }
    }

    static gboolean loadFailed(WebKitLibrary::Widget*, int, gchar* uri, GError* error, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const bool cancelled = g_error_matches(error, state->library->webkitNetworkErrorQuark(), WebKitLibrary::kCancelled) == TRUE;
        state->events->send("loadFailed", {{"url", uri != nullptr ? uri : ""}, {"code", cancelled ? "cancelled" : "loadFailed"}, {"message", error->message}});
        return FALSE;
    }

    static void uriChanged(WebKitLibrary::Widget* view, GParamSpec*, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* uri = state->library->webkitWebViewGetUri(view);
        state->events->send("urlChanged", {{"url", uri != nullptr ? uri : ""}});
    }

    static void titleChanged(WebKitLibrary::Widget* view, GParamSpec*, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* title = state->library->webkitWebViewGetTitle(view);
        state->events->send("titleChanged", {{"title", title != nullptr ? title : ""}});
    }

    static void historyChanged(WebKitLibrary::History*, void*, gpointer, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        state->events->send("navigation", {{"canGoBack", state->library->webkitWebViewCanGoBack(state->web) == TRUE}, {"canGoForward", state->library->webkitWebViewCanGoForward(state->web) == TRUE}});
    }

    // Takes the messages of a page that the list allows. WebKitGTK tells no frame of a message, so a frame inside an allowed page reaches the app too.
    static void received(WebKitLibrary::ContentManager*, WebKitLibrary::ScriptResult* result, gpointer user) {
        const auto* state = static_cast<const State*>(user);
        const char* uri = state->library->webkitWebViewGetUri(state->web);
        const std::string url = uri != nullptr ? uri : "";
        WebKitLibrary::Value* value = state->library->webkitJavascriptResultGetJsValue(result);
        if (!state->settings.allows(url, kPackageOrigin) || state->library->jscValueIsString(value) == FALSE) {
            return;
        }
        gchar* text = state->library->jscValueToString(value);
        state->events->send("message", {{"text", text}, {"url", url}});
        g_free(text);
    }

    void load(const nlohmann::json& page) {
        if (page.contains("file")) {
            const std::string url = std::string(kPackageOrigin) + page["file"].get<std::string>();
            library->webkitWebViewLoadUri(web, url.c_str());
            return;
        }
        if (page.contains("html")) {
            const std::string base = page.value("base", std::string());
            const std::string url = std::string(kPackageOrigin) + (base.empty() ? "" : base + "/");
            library->webkitWebViewLoadHtml(web, page["html"].get<std::string>().c_str(), url.c_str());
            return;
        }
        library->webkitWebViewLoadUri(web, page.value("url", std::string("about:blank")).c_str());
    }

    void close() {
        g_cancellable_cancel(cancellable);
        g_object_unref(cancellable);
        for (const auto& entry : waiting) {
            GError* error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED, "The web view went away.");
            library->webkitUriSchemeRequestFinishError(entry.second, error);
            g_error_free(error);
            g_object_unref(entry.second);
        }
        waiting.clear();
        g_signal_handlers_disconnect_by_data(web, this);
        g_signal_handlers_disconnect_by_data(plug, this);
        library->gdkWindowRemoveFilter(library->gtkWidgetGetWindow(plug), &State::filtered, this);
        g_signal_handlers_disconnect_by_data(library->webkitWebViewGetBackForwardList(web), this);
        g_signal_handlers_disconnect_by_data(library->webkitWebViewGetUserContentManager(web), this);
        g_object_set_data(G_OBJECT(web), kPageKey, nullptr);
        g_object_unref(accessible);
        library->gtkWidgetDestroy(plug);
    }

    // Answers a script that WebKitGTK ran, unless the page went away meanwhile, which cancels the call.
    static void evaluated(GObject* source, GAsyncResult* result, gpointer user) {
        const std::unique_ptr<const Pending> pending(static_cast<const Pending*>(user));
        GError* error = nullptr;
        WebKitLibrary::Value* value = pending->library->webkitWebViewEvaluateJavascriptFinish(reinterpret_cast<WebKitLibrary::Widget*>(source), result, &error);
        if (value == nullptr) {
            pending->done(false, error->message);
            g_error_free(error);
        } else {
            gchar* text = pending->library->jscValueToString(value);
            pending->done(true, text);
            g_free(text);
            g_object_unref(value);
        }
    }

    static void cleared(GObject* source, GAsyncResult* result, gpointer user) {
        const std::unique_ptr<const Pending> pending(static_cast<const Pending*>(user));
        GError* error = nullptr;
        if (pending->library->webkitWebsiteDataManagerClearFinish(reinterpret_cast<WebKitLibrary::DataManager*>(source), result, &error) == FALSE) {
            pending->done(false, error->message);
            g_error_free(error);
        } else {
            pending->done(true, {});
        }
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
    return state->library->gdkX11WindowGetXid(state->library->gtkWidgetGetWindow(state->plug));
}

std::string WebViewPage::getAccessible() const {
    gchar* id = state->library->atkPlugGetId(state->accessible);
    std::string result = id != nullptr ? id : "";
    g_free(id);
    return result;
}

void WebViewPage::setParams(const WebViewSettings& settings) {
    state->settings = settings;
}

void WebViewPage::setVisible(bool visible) {
    state->library->gtkWidgetSetVisible(state->plug, visible ? TRUE : FALSE);
}

void WebViewPage::focus(bool) {
    state->takeFocus();
}

void WebViewPage::load(const nlohmann::json& page) {
    state->load(page);
}

void WebViewPage::goBack() {
    state->library->webkitWebViewGoBack(state->web);
}

void WebViewPage::goForward() {
    state->library->webkitWebViewGoForward(state->web);
}

void WebViewPage::reload() {
    state->library->webkitWebViewReload(state->web);
}

void WebViewPage::stopLoading() {
    state->library->webkitWebViewStopLoading(state->web);
}

void WebViewPage::post(std::string_view text) {
    const std::string script = "window.haylen && window.haylen.deliver(" + WebViewSettings::literal(text) + ")";
    state->library->webkitWebViewEvaluateJavascript(state->web, script.c_str(), -1, nullptr, nullptr, state->cancellable, nullptr, nullptr);
}

void WebViewPage::evaluate(std::string_view script, Done done) {
    const std::string text(script);
    state->library->webkitWebViewEvaluateJavascript(state->web, text.c_str(), -1, nullptr, nullptr, state->cancellable, &State::evaluated, new State::Pending{state->library, std::move(done)});
}

void WebViewPage::respond(int request, int status, std::string_view type, std::vector<std::byte> bytes) {
    state->respond(request, status, type, bytes);
}

// WebKitGTK keeps the data of every page of the default context in one manager, which clears it without a view.
void WebViewPage::clearData(const Kinds& kinds, const std::string&, std::uint64_t, Done done) {
    const auto library = std::make_shared<const WebKitLibrary>();
    State::prepare(library);
    int types = 0;
    types |= kinds.cookies ? WebKitLibrary::kCookies : 0;
    types |= kinds.cache ? WebKitLibrary::kMemoryCache | WebKitLibrary::kDiskCache : 0;
    types |= kinds.storage ? WebKitLibrary::kLocalStorage | WebKitLibrary::kSessionStorage | WebKitLibrary::kDatabases | WebKitLibrary::kServiceWorkers : 0;
    WebKitLibrary::DataManager* manager = library->webkitWebContextGetWebsiteDataManager(library->webkitWebContextGetDefault());
    // The manager makes its store with the first page or the first setting read from it, and clearing it before that ends the process.
    static_cast<void>(library->webkitWebsiteDataManagerGetItpEnabled(manager));
    library->webkitWebsiteDataManagerClear(manager, types, 0, nullptr, &State::cleared, new State::Pending{library, std::move(done)});
}

} // namespace webview_plugin
