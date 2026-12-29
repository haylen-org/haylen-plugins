#include "../WebViewPage.hpp"

#include <windows.h>

#include <shellapi.h>
#include <shlwapi.h>
#include <wrl.h>

#include <WebView2.h>

#include <map>
#include <string>
#include <utility>

#include "../WebViewFailure.hpp"

namespace webview_plugin {

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

// A page of WebView2 in a child window of the window of the app. The environment and the controller of WebView2 arrive asynchronously, so the page reports `ready` once the controller shows, and the calls before that wait for it. Every callback of WebView2 runs on the frame thread, the apartment of COM whose message loop delivers them, and holds the state only weakly, so a callback after the node let the view go does nothing.
struct WebViewPage::State : std::enable_shared_from_this<State> {
    static constexpr const wchar_t* kWindowClass = L"HaylenWebView";
    static constexpr std::string_view kPackageOrigin = "https://haylen-webview.example/";
    static constexpr const wchar_t* kPackageFilter = L"https://haylen-webview.example/*";

    // A request of the page for a file of the package, which waits for the answer of Lua.
    struct Waiting {
        ComPtr<ICoreWebView2WebResourceRequestedEventArgs> args;
        ComPtr<ICoreWebView2Deferral> deferral;
    };

    std::uint64_t id = 0;
    WebViewSettings settings;
    std::unique_ptr<WebViewEvents> events;
    HWND window = nullptr;
    ComPtr<ICoreWebView2Environment> environment;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    std::map<int, Waiting> waiting;
    int next = 0;
    nlohmann::json pendingPage;
    std::string html;
    std::string htmlPath;

    State(std::uint64_t value, const WebViewSettings& given, std::unique_ptr<WebViewEvents> sink) : id(value), settings(given), events(std::move(sink)) {}

    static std::wstring wide(std::string_view text) {
        const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring result(static_cast<std::size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
        return result;
    }

    static std::string narrow(const wchar_t* text) {
        if (text == nullptr) {
            return {};
        }
        const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        std::string result(static_cast<std::size_t>(size > 0 ? size - 1 : 0), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
        return result;
    }

    // Takes a text that WebView2 allocated and frees it.
    static std::string take(LPWSTR text) {
        std::string result = narrow(text);
        CoTaskMemFree(text);
        return result;
    }

    // Registers the class of the child windows once for the process, where a later registration finds it already there.
    static void registerClass() {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &State::windowProcedure;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = kWindowClass;
        if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            throw WebViewFailure("Windows refused the window of a web view: error " + std::to_string(GetLastError()) + ".", "failed");
        }
    }

    // Keeps the controller of WebView2 the size of the child window, which the engine places with its node.
    static LRESULT CALLBACK windowProcedure(HWND handle, UINT message, WPARAM wide, LPARAM low) noexcept {
        auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (message == WM_SIZE && state != nullptr && state->controller) {
            RECT bounds{};
            GetClientRect(handle, &bounds);
            state->controller->put_Bounds(bounds);
        }
        return DefWindowProcW(handle, message, wide, low);
    }

    void open(HWND parent) {
        registerClass();
        window = CreateWindowExW(0, kWindowClass, L"", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 1, 1, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (window == nullptr) {
            throw WebViewFailure("Windows refused the window of a web view: error " + std::to_string(GetLastError()) + ".", "failed");
        }
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

        const std::weak_ptr<State> weak = weak_from_this();
        const std::wstring folder = wide(settings.dataFolder);
        // clang-format off
        const HRESULT started = CreateCoreWebView2EnvironmentWithOptions(nullptr, folder.empty() ? nullptr : folder.c_str(), nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([weak](HRESULT result, ICoreWebView2Environment* created) -> HRESULT {
                if (const std::shared_ptr<State> state = weak.lock()) {
                    state->created(result, created);
                }
                return S_OK;
            }).Get());
        // clang-format on
        if (FAILED(started)) {
            close();
            throw WebViewFailure(runtimeMissing(started), "unsupported");
        }
    }

    static std::string runtimeMissing(HRESULT result) {
        if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            return "The WebView2 Runtime is not installed on this computer. Windows 11 holds it, and Windows 10 installs it from Microsoft.";
        }
        return "WebView2 did not start: error " + std::to_string(static_cast<long>(result)) + ".";
    }

    void created(HRESULT result, ICoreWebView2Environment* created) {
        if (FAILED(result) || created == nullptr) {
            events->fail("unsupported", runtimeMissing(result));
            return;
        }
        environment = created;
        const std::weak_ptr<State> weak = weak_from_this();
        // clang-format off
        environment->CreateCoreWebView2Controller(window, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([weak](HRESULT made, ICoreWebView2Controller* given) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->attached(made, given);
            }
            return S_OK;
        }).Get());
        // clang-format on
    }

    void attached(HRESULT result, ICoreWebView2Controller* given) {
        if (FAILED(result) || given == nullptr) {
            events->fail("failed", "WebView2 made no view: error " + std::to_string(static_cast<long>(result)) + ".");
            return;
        }
        controller = given;
        controller->get_CoreWebView2(&web);
        RECT bounds{};
        GetClientRect(window, &bounds);
        controller->put_Bounds(bounds);
        if (settings.transparent) {
            ComPtr<ICoreWebView2Controller2> second;
            if (SUCCEEDED(controller.As(&second))) {
                second->put_DefaultBackgroundColor({0, 0, 0, 0});
            }
        }

        ComPtr<ICoreWebView2Settings> options;
        web->get_Settings(&options);
        options->put_AreDevToolsEnabled(FALSE);
        web->AddScriptToExecuteOnDocumentCreated(wide(settings.script).c_str(), nullptr);
        web->AddWebResourceRequestedFilter(kPackageFilter, COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        listen();
        ShowWindow(window, SW_SHOWNA);
        events->send("attached", {{"view", id}});
        events->ready();
        load(pendingPage.is_null() ? settings.page : pendingPage);
    }

    void listen() {
        const std::weak_ptr<State> weak = weak_from_this();
        EventRegistrationToken token{};
        // clang-format off
        web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->starting(args);
            }
            return S_OK;
        }).Get(), &token);
        web->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->completed(args);
            }
            return S_OK;
        }).Get(), &token);
        web->add_SourceChanged(Callback<ICoreWebView2SourceChangedEventHandler>([weak](ICoreWebView2*, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->events->send("urlChanged", {{"url", state->source()}});
            }
            return S_OK;
        }).Get(), &token);
        web->add_HistoryChanged(Callback<ICoreWebView2HistoryChangedEventHandler>([weak](ICoreWebView2*, IUnknown*) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->history();
            }
            return S_OK;
        }).Get(), &token);
        web->add_DocumentTitleChanged(Callback<ICoreWebView2DocumentTitleChangedEventHandler>([weak](ICoreWebView2*, IUnknown*) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->title();
            }
            return S_OK;
        }).Get(), &token);
        web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->newWindow(args);
            }
            return S_OK;
        }).Get(), &token);
        web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->message(args);
            }
            return S_OK;
        }).Get(), &token);
        web->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([weak](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->requested(args);
            }
            return S_OK;
        }).Get(), &token);
        controller->add_GotFocus(Callback<ICoreWebView2FocusChangedEventHandler>([weak](ICoreWebView2Controller*, IUnknown*) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->events->focused();
            }
            return S_OK;
        }).Get(), &token);
        controller->add_LostFocus(Callback<ICoreWebView2FocusChangedEventHandler>([weak](ICoreWebView2Controller*, IUnknown*) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->events->blurred();
            }
            return S_OK;
        }).Get(), &token);
        controller->add_MoveFocusRequested(Callback<ICoreWebView2MoveFocusRequestedEventHandler>([weak](ICoreWebView2Controller*, ICoreWebView2MoveFocusRequestedEventArgs* args) -> HRESULT {
            if (const std::shared_ptr<State> state = weak.lock()) {
                state->focusLeft(args);
            }
            return S_OK;
        }).Get(), &token);
        // clang-format on
    }

    std::string source() const {
        LPWSTR text = nullptr;
        web->get_Source(&text);
        return take(text);
    }

    void history() const {
        BOOL back = FALSE;
        BOOL forward = FALSE;
        web->get_CanGoBack(&back);
        web->get_CanGoForward(&forward);
        events->send("navigation", {{"canGoBack", back == TRUE}, {"canGoForward", forward == TRUE}});
    }

    void title() const {
        LPWSTR text = nullptr;
        web->get_DocumentTitle(&text);
        events->send("titleChanged", {{"title", take(text)}});
    }

    // Refuses an address outside the list and opens it in the browser of the system when the view asks for it.
    void block(const std::string& url) const {
        bool opened = false;
        if (settings.opensExternal) {
            const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", wide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL));
            opened = result > 32;
        }
        events->send("urlBlocked", {{"url", url}, {"opened", opened}});
    }

    void starting(ICoreWebView2NavigationStartingEventArgs* args) const {
        LPWSTR text = nullptr;
        args->get_Uri(&text);
        const std::string url = take(text);
        if (!settings.allows(url, kPackageOrigin)) {
            args->put_Cancel(TRUE);
            block(url);
            return;
        }
        events->send("loadStarted", {{"url", url}});
    }

    void completed(ICoreWebView2NavigationCompletedEventArgs* args) const {
        BOOL success = FALSE;
        args->get_IsSuccess(&success);
        if (success == TRUE) {
            events->send("loaded", {{"url", source()}});
            return;
        }
        COREWEBVIEW2_WEB_ERROR_STATUS status = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
        args->get_WebErrorStatus(&status);
        const std::string code = status == COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED ? "cancelled" : "loadFailed";
        events->send("loadFailed", {{"url", source()}, {"code", code}, {"message", "The page did not load: error " + std::to_string(static_cast<int>(status)) + " of WebView2."}});
    }

    // A link that opens a new window opens in this view when the list allows it, since the view has no windows of its own.
    void newWindow(ICoreWebView2NewWindowRequestedEventArgs* args) const {
        args->put_Handled(TRUE);
        LPWSTR text = nullptr;
        args->get_Uri(&text);
        const std::string url = take(text);
        if (settings.allows(url, kPackageOrigin)) {
            web->Navigate(wide(url).c_str());
            return;
        }
        block(url);
    }

    // Takes the messages of the main frame of a page that the list allows, which is the only frame that WebView2 hears.
    void message(ICoreWebView2WebMessageReceivedEventArgs* args) const {
        LPWSTR origin = nullptr;
        args->get_Source(&origin);
        const std::string url = take(origin);
        LPWSTR text = nullptr;
        if (!settings.allows(url, kPackageOrigin) || FAILED(args->TryGetWebMessageAsString(&text))) {
            return;
        }
        events->send("message", {{"text", take(text)}, {"url", url}});
    }

    // Answers the text of a page at the folder of its base, or asks the Lua of the app for a file of the package.
    void requested(ICoreWebView2WebResourceRequestedEventArgs* args) {
        ComPtr<ICoreWebView2WebResourceRequest> request;
        args->get_Request(&request);
        LPWSTR text = nullptr;
        request->get_Uri(&text);
        const std::string url = take(text);
        if (!url.starts_with(kPackageOrigin)) {
            return;
        }
        std::string path = url.substr(kPackageOrigin.size());
        path = path.substr(0, path.find_first_of("?#"));
        path = unescape(path);
        if (!html.empty() && path == htmlPath) {
            answer(args, 200, "text/html", std::vector<std::byte>(reinterpret_cast<const std::byte*>(html.data()), reinterpret_cast<const std::byte*>(html.data() + html.size())));
            return;
        }

        next += 1;
        Waiting entry{.args = args, .deferral = nullptr};
        args->GetDeferral(&entry.deferral);
        waiting.emplace(next, std::move(entry));
        events->send("fileRequested", {{"request", next}, {"path", path}});
    }

    static std::string unescape(const std::string& path) {
        std::wstring text = wide(path);
        DWORD size = static_cast<DWORD>(text.size()) + 1;
        UrlUnescapeW(text.data(), nullptr, &size, URL_UNESCAPE_INPLACE | URL_UNESCAPE_AS_UTF8);
        return narrow(text.c_str());
    }

    void answer(ICoreWebView2WebResourceRequestedEventArgs* args, int status, std::string_view type, const std::vector<std::byte>& bytes) const {
        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()), static_cast<UINT>(bytes.size())));
        const std::wstring headers = L"Content-Type: " + wide(type) + L"\r\nCache-Control: no-cache";
        ComPtr<ICoreWebView2WebResourceResponse> response;
        environment->CreateWebResourceResponse(stream.Get(), status, status < 300 ? L"OK" : L"Error", headers.c_str(), &response);
        args->put_Response(response.Get());
    }

    void respond(int request, int status, std::string_view type, const std::vector<std::byte>& bytes) {
        const auto found = waiting.find(request);
        if (found == waiting.end()) {
            return;
        }
        answer(found->second.args.Get(), status, type, bytes);
        found->second.deferral->Complete();
        waiting.erase(found);
    }

    // Gives the keyboard back to the window of the app before the node hears that the focus left past a control of the page.
    void focusLeft(ICoreWebView2MoveFocusRequestedEventArgs* args) const {
        COREWEBVIEW2_MOVE_FOCUS_REASON reason = COREWEBVIEW2_MOVE_FOCUS_REASON_NEXT;
        args->get_Reason(&reason);
        args->put_Handled(TRUE);
        SetFocus(GetParent(window));
        events->focusLeft(reason != COREWEBVIEW2_MOVE_FOCUS_REASON_PREVIOUS);
    }

    // Opens a page once the controller is there, and keeps it for then before.
    void load(const nlohmann::json& page) {
        if (!web) {
            pendingPage = page;
            return;
        }
        html.clear();
        if (page.contains("file")) {
            web->Navigate(wide(std::string(kPackageOrigin) + page["file"].get<std::string>()).c_str());
            return;
        }
        if (page.contains("html")) {
            const std::string base = page.value("base", std::string());
            html = page["html"].get<std::string>();
            htmlPath = base.empty() ? std::string() : base + "/";
            web->Navigate(wide(std::string(kPackageOrigin) + htmlPath).c_str());
            return;
        }
        web->Navigate(wide(page.value("url", std::string("about:blank"))).c_str());
    }

    // Makes a hidden view in the window of the app, whose profile is the profile of every page of the app.
    static void clearIn(const std::shared_ptr<State>& cleaner, HWND parent, COREWEBVIEW2_BROWSING_DATA_KINDS kinds, const Done& done) {
        // clang-format off
        cleaner->environment->CreateCoreWebView2Controller(parent, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([cleaner, kinds, done](HRESULT result, ICoreWebView2Controller* made) -> HRESULT {
            if (FAILED(result) || made == nullptr) {
                done(false, "WebView2 made no view to clear the data of the pages: error " + std::to_string(static_cast<long>(result)) + ".");
                return S_OK;
            }
            cleaner->controller = made;
            cleaner->controller->put_IsVisible(FALSE);
            State::clearProfile(cleaner, kinds, done);
            return S_OK;
        }).Get());
        // clang-format on
    }

    static void clearProfile(const std::shared_ptr<State>& cleaner, COREWEBVIEW2_BROWSING_DATA_KINDS kinds, const Done& done) {
        ComPtr<ICoreWebView2> core;
        ComPtr<ICoreWebView2_13> thirteenth;
        ComPtr<ICoreWebView2Profile> profile;
        ComPtr<ICoreWebView2Profile2> second;
        cleaner->controller->get_CoreWebView2(&core);
        if (FAILED(core.As(&thirteenth)) || FAILED(thirteenth->get_Profile(&profile)) || FAILED(profile.As(&second))) {
            cleaner->controller->Close();
            done(false, "The WebView2 Runtime of this computer clears no data of the pages. Update it from Microsoft.");
            return;
        }
        // clang-format off
        second->ClearBrowsingData(kinds, Callback<ICoreWebView2ClearBrowsingDataCompletedHandler>([cleaner, done](HRESULT result) -> HRESULT {
            cleaner->controller->Close();
            done(SUCCEEDED(result), "WebView2 did not clear the data of the pages: error " + std::to_string(static_cast<long>(result)) + ".");
            return S_OK;
        }).Get());
        // clang-format on
    }

    void close() {
        for (auto& entry : waiting) {
            answer(entry.second.args.Get(), 410, "text/plain", {});
            entry.second.deferral->Complete();
        }
        waiting.clear();
        if (controller) {
            controller->Close();
        }
        if (window != nullptr) {
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            DestroyWindow(window);
        }
    }
};

WebViewPage::WebViewPage(std::uint64_t id, const WebViewSettings& settings, std::uint64_t parent, std::unique_ptr<WebViewEvents> events) : state(std::make_shared<State>(id, settings, std::move(events))) {
    state->open(reinterpret_cast<HWND>(parent));
}

WebViewPage::~WebViewPage() {
    state->close();
}

std::uint64_t WebViewPage::getWindow() const {
    return reinterpret_cast<std::uint64_t>(state->window);
}

std::string WebViewPage::getAccessible() const {
    return {};
}

void WebViewPage::setParams(const WebViewSettings& settings) {
    state->settings = settings;
}

void WebViewPage::setVisible(bool visible) {
    if (state->controller) {
        state->controller->put_IsVisible(visible ? TRUE : FALSE);
    }
}

void WebViewPage::focus(bool last) {
    if (state->controller) {
        state->controller->MoveFocus(last ? COREWEBVIEW2_MOVE_FOCUS_REASON_PREVIOUS : COREWEBVIEW2_MOVE_FOCUS_REASON_NEXT);
    }
}

void WebViewPage::load(const nlohmann::json& page) {
    state->load(page);
}

void WebViewPage::goBack() {
    if (state->web) {
        state->web->GoBack();
    }
}

void WebViewPage::goForward() {
    if (state->web) {
        state->web->GoForward();
    }
}

void WebViewPage::reload() {
    if (state->web) {
        state->web->Reload();
    }
}

void WebViewPage::stopLoading() {
    if (state->web) {
        state->web->Stop();
    }
}

void WebViewPage::post(std::string_view text) {
    if (state->web) {
        const std::string script = "window.haylen && window.haylen.deliver(" + WebViewSettings::literal(text) + ")";
        state->web->ExecuteScript(State::wide(script).c_str(), nullptr);
    }
}

// WebView2 answers a script with the JSON of its value, here the JSON text that the wrapped script returns.
void WebViewPage::evaluate(std::string_view script, Done done) {
    if (!state->web) {
        done(false, "The page of the web view is still starting.");
        return;
    }
    // clang-format off
    state->web->ExecuteScript(State::wide(script).c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>([done](HRESULT result, LPCWSTR json) -> HRESULT {
        const nlohmann::json parsed = nlohmann::json::parse(State::narrow(json), nullptr, false);
        if (FAILED(result) || !parsed.is_string()) {
            done(false, "The script did not run in the page, which may hold a mistake of its syntax.");
            return S_OK;
        }
        done(true, parsed.get<std::string>());
        return S_OK;
    }).Get());
    // clang-format on
}

void WebViewPage::respond(int request, int status, std::string_view type, std::vector<std::byte> bytes) {
    state->respond(request, status, type, bytes);
}

// WebView2 clears the data of a profile through a view of it, so a hidden view in the window of the app clears the profile of the pages of the app and closes.
void WebViewPage::clearData(const Kinds& kinds, const std::string& dataFolder, std::uint64_t window, Done done) {
    int mask = 0;
    mask |= kinds.cookies ? COREWEBVIEW2_BROWSING_DATA_KINDS_COOKIES : 0;
    mask |= kinds.cache ? COREWEBVIEW2_BROWSING_DATA_KINDS_DISK_CACHE | COREWEBVIEW2_BROWSING_DATA_KINDS_CACHE_STORAGE : 0;
    mask |= kinds.storage ? COREWEBVIEW2_BROWSING_DATA_KINDS_ALL_DOM_STORAGE : 0;
    if (window == 0) {
        done(false, "The app has no window yet, which WebView2 needs to clear the data of the pages.");
        return;
    }
    auto cleaner = std::make_shared<WebViewPage::State>(0, WebViewSettings(nlohmann::json{{"dataFolder", dataFolder}}), nullptr);
    const std::wstring folder = State::wide(dataFolder);
    const auto parent = reinterpret_cast<HWND>(window);
    // clang-format off
    const HRESULT started = CreateCoreWebView2EnvironmentWithOptions(nullptr, folder.empty() ? nullptr : folder.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([cleaner, parent, mask, done](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
            if (FAILED(result) || environment == nullptr) {
                done(false, State::runtimeMissing(result));
                return S_OK;
            }
            cleaner->environment = environment;
            State::clearIn(cleaner, parent, static_cast<COREWEBVIEW2_BROWSING_DATA_KINDS>(mask), done);
            return S_OK;
        }).Get());
    // clang-format on
    if (FAILED(started)) {
        done(false, State::runtimeMissing(started));
    }
}

} // namespace webview_plugin
