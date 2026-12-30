#pragma once

#include <gio/gio.h>

#include <X11/Xlib.h>

namespace webview_plugin {

// The functions of WebKitGTK, GTK 3, GDK, ATK and JavaScriptCore that a page calls, in the C interfaces that their libraries keep, which load while the app runs. So an app builds without their headers, starts on a system without WebKitGTK and shows its pages through the interface 4.1 or 4.0, which share these functions. Each pointer has the name of its function.
class WebKitLibrary final {
  public:
    // The objects of the libraries, which only they look into. A web view, a plug and every container are widgets.
    struct Accessible;
    struct ContentManager;
    struct Context;
    struct DataManager;
    struct Display;
    struct FileRequest;
    struct FileResponse;
    struct History;
    struct NavigationAction;
    struct PolicyDecision;
    struct Request;
    struct ScriptResult;
    struct SecurityManager;
    struct UserScript;
    struct Value;
    struct Widget;
    struct Window;

    // A change of the focus of a window as GDK hands it to a widget.
    struct FocusEvent {
        int type;
        Window* window;
        gint8 sent;
        gint16 focused;
    };

    // The class of a widget up to the handlers of the focus, whose place among the handlers GTK 3 keeps.
    struct WidgetClass {
        GObjectClass parent;
        guint activation;
        void (*handlers[41])();
        gboolean (*focusIn)(Widget* widget, FocusEvent* event);
        gboolean (*focusOut)(Widget* widget, FocusEvent* event);
    };

    // Reads an event of the X server before GDK does and answers `kContinue`.
    using Filter = int (*)(void* native, void* event, void* user);
    using Requested = void (*)(FileRequest* request, void* user);

    static constexpr int kContinue = 0;
    static constexpr int kFocusChange = 12;
    static constexpr int kKeyPresses = 1 << 10;
    static constexpr int kKeyReleases = 1 << 11;
    static constexpr int kFocusChanges = 1 << 14;
    static constexpr int kTabBackward = 1;
    static constexpr int kTopFrame = 1;
    static constexpr int kDocumentStart = 0;
    static constexpr int kLoadStarted = 0;
    static constexpr int kLoadFinished = 3;
    static constexpr int kNavigation = 0;
    static constexpr int kNewWindow = 1;
    static constexpr int kCancelled = 302;
    static constexpr int kMemoryCache = 1 << 0;
    static constexpr int kDiskCache = 1 << 1;
    static constexpr int kSessionStorage = 1 << 3;
    static constexpr int kLocalStorage = 1 << 4;
    static constexpr int kDatabases = 1 << 6;
    static constexpr int kCookies = 1 << 8;
    static constexpr int kServiceWorkers = 1 << 12;

    // Loads the functions, and throws a `WebViewFailure` that names what the system lacks.
    WebKitLibrary();

    Accessible* (*atkPlugNew)() = nullptr;
    void (*atkPlugSetChild)(Accessible* plug, Accessible* child) = nullptr;
    char* (*atkPlugGetId)(Accessible* plug) = nullptr;
    Display* (*gdkDisplayGetDefault)() = nullptr;
    void (*gdkSetAllowedBackends)(const char* names) = nullptr;
    ::Display* (*gdkX11DisplayGetXdisplay)(Display* display) = nullptr;
    FocusEvent* (*gdkEventNew)(int type) = nullptr;
    void (*gdkEventFree)(FocusEvent* event) = nullptr;
    void (*gdkWindowAddFilter)(Window* window, Filter filter, void* user) = nullptr;
    void (*gdkWindowRemoveFilter)(Window* window, Filter filter, void* user) = nullptr;
    Display* (*gdkWindowGetDisplay)(Window* window) = nullptr;
    int (*gdkWindowGetEvents)(Window* window) = nullptr;
    void (*gdkWindowSetEvents)(Window* window, int events) = nullptr;
    ::Window (*gdkX11WindowGetXid)(Window* window) = nullptr;
    void (*gtkContainerAdd)(Widget* container, Widget* child) = nullptr;
    void (*gtkDisableSetlocale)() = nullptr;
    gboolean (*gtkInitCheck)(int* count, char*** arguments) = nullptr;
    Widget* (*gtkPlugNew)(::Window parent) = nullptr;
    void (*gtkWidgetAddEvents)(Widget* widget, int events) = nullptr;
    void (*gtkWidgetDestroy)(Widget* widget) = nullptr;
    Accessible* (*gtkWidgetGetAccessible)(Widget* widget) = nullptr;
    Window* (*gtkWidgetGetWindow)(Widget* widget) = nullptr;
    void (*gtkWidgetGrabFocus)(Widget* widget) = nullptr;
    void (*gtkWidgetSetVisible)(Widget* widget, gboolean visible) = nullptr;
    void (*gtkWidgetShowAll)(Widget* widget) = nullptr;
    GType (*gtkWindowGetType)() = nullptr;
    gboolean (*jscValueIsString)(Value* value) = nullptr;
    char* (*jscValueToString)(Value* value) = nullptr;
    Value* (*webkitJavascriptResultGetJsValue)(ScriptResult* result) = nullptr;
    Request* (*webkitNavigationActionGetRequest)(NavigationAction* action) = nullptr;
    NavigationAction* (*webkitNavigationPolicyDecisionGetNavigationAction)(PolicyDecision* decision) = nullptr;
    GQuark (*webkitNetworkErrorQuark)() = nullptr;
    void (*webkitPolicyDecisionIgnore)(PolicyDecision* decision) = nullptr;
    void (*webkitPolicyDecisionUse)(PolicyDecision* decision) = nullptr;
    void (*webkitSecurityManagerRegisterUriSchemeAsCorsEnabled)(SecurityManager* manager, const char* scheme) = nullptr;
    void (*webkitSecurityManagerRegisterUriSchemeAsSecure)(SecurityManager* manager, const char* scheme) = nullptr;
    gboolean (*webkitSecurityManagerUriSchemeIsSecure)(SecurityManager* manager, const char* scheme) = nullptr;
    const char* (*webkitUriRequestGetUri)(Request* request) = nullptr;
    void (*webkitUriSchemeRequestFinishError)(FileRequest* request, GError* error) = nullptr;
    void (*webkitUriSchemeRequestFinishWithResponse)(FileRequest* request, FileResponse* response) = nullptr;
    const char* (*webkitUriSchemeRequestGetPath)(FileRequest* request) = nullptr;
    Widget* (*webkitUriSchemeRequestGetWebView)(FileRequest* request) = nullptr;
    FileResponse* (*webkitUriSchemeResponseNew)(GInputStream* stream, gint64 size) = nullptr;
    void (*webkitUriSchemeResponseSetContentType)(FileResponse* response, const char* type) = nullptr;
    void (*webkitUriSchemeResponseSetStatus)(FileResponse* response, guint status, const char* reason) = nullptr;
    void (*webkitUserContentManagerAddScript)(ContentManager* manager, UserScript* script) = nullptr;
    ContentManager* (*webkitUserContentManagerNew)() = nullptr;
    gboolean (*webkitUserContentManagerRegisterScriptMessageHandler)(ContentManager* manager, const char* name) = nullptr;
    UserScript* (*webkitUserScriptNew)(const char* source, int frames, int time, const char* const* allowed, const char* const* blocked) = nullptr;
    void (*webkitUserScriptUnref)(UserScript* script) = nullptr;
    Context* (*webkitWebContextGetDefault)() = nullptr;
    SecurityManager* (*webkitWebContextGetSecurityManager)(Context* context) = nullptr;
    DataManager* (*webkitWebContextGetWebsiteDataManager)(Context* context) = nullptr;
    void (*webkitWebContextRegisterUriScheme)(Context* context, const char* scheme, Requested requested, void* user, GDestroyNotify destroy) = nullptr;
    gboolean (*webkitWebViewCanGoBack)(Widget* view) = nullptr;
    gboolean (*webkitWebViewCanGoForward)(Widget* view) = nullptr;
    void (*webkitWebViewEvaluateJavascript)(Widget* view, const char* script, gssize length, const char* world, const char* source, GCancellable* cancellable, GAsyncReadyCallback done, void* user) = nullptr;
    Value* (*webkitWebViewEvaluateJavascriptFinish)(Widget* view, GAsyncResult* result, GError** error) = nullptr;
    History* (*webkitWebViewGetBackForwardList)(Widget* view) = nullptr;
    const char* (*webkitWebViewGetTitle)(Widget* view) = nullptr;
    const char* (*webkitWebViewGetUri)(Widget* view) = nullptr;
    ContentManager* (*webkitWebViewGetUserContentManager)(Widget* view) = nullptr;
    void (*webkitWebViewGoBack)(Widget* view) = nullptr;
    void (*webkitWebViewGoForward)(Widget* view) = nullptr;
    void (*webkitWebViewLoadHtml)(Widget* view, const char* html, const char* base) = nullptr;
    void (*webkitWebViewLoadUri)(Widget* view, const char* uri) = nullptr;
    Widget* (*webkitWebViewNewWithUserContentManager)(ContentManager* manager) = nullptr;
    void (*webkitWebViewReload)(Widget* view) = nullptr;
    void (*webkitWebViewStopLoading)(Widget* view) = nullptr;
    void (*webkitWebsiteDataManagerClear)(DataManager* manager, int types, gint64 span, GCancellable* cancellable, GAsyncReadyCallback done, void* user) = nullptr;
    gboolean (*webkitWebsiteDataManagerClearFinish)(DataManager* manager, GAsyncResult* result, GError** error) = nullptr;
    gboolean (*webkitWebsiteDataManagerGetItpEnabled)(DataManager* manager) = nullptr;
};

} // namespace webview_plugin
