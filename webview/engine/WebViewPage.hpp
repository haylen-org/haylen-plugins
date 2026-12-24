#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "WebViewEvents.hpp"
#include "WebViewSettings.hpp"

namespace webview_plugin {

// One web view of a desktop in a child window of the window of the app, which `windows/WebViewPage.cpp` makes with WebView2 and `linux/WebViewPage.cpp` with WebKitGTK in a plug of GTK 3 on X11. It serves the files of the package through the Lua of the app, decides every navigation by the list of allowed origins, runs the script of `window.haylen` before the scripts of every page and reports the loading, the address, the title and the history of the page to its node. Its callbacks run on the frame thread, where the message loop of Windows and the main context of GLib deliver them.
class WebViewPage final {
  public:
    // What `clearData` clears.
    struct Kinds {
        bool cookies = false;
        bool cache = false;
        bool storage = false;
    };

    // Receives the answer of an asynchronous call once: whether it succeeded and its text, or the sentence of its failure.
    using Done = std::function<void(bool ok, std::string text)>;

    WebViewPage(std::uint64_t id, const WebViewSettings& settings, std::uint64_t parent, std::unique_ptr<WebViewEvents> events);
    ~WebViewPage();

    WebViewPage(const WebViewPage&) = delete;
    WebViewPage& operator=(const WebViewPage&) = delete;

    [[nodiscard]] std::uint64_t getWindow() const;
    [[nodiscard]] std::string getAccessible() const;
    void setParams(const WebViewSettings& settings);
    void setVisible(bool visible);
    void focus(bool last);

    void load(const nlohmann::json& page);
    void goBack();
    void goForward();
    void reload();
    void stopLoading();
    // Delivers a JSON text to the `message` event of `window.haylen` in the page.
    void post(std::string_view text);
    // Runs the wrapped script of `evaluateAsync`, which returns the JSON text of its value.
    void evaluate(std::string_view script, Done done);
    // Completes a request of the page for a file of the package with the answer of Lua.
    void respond(int request, int status, std::string_view type, std::vector<std::byte> bytes);

    // Clears the data of the pages of every web view of the app, whose folder is `dataFolder`, with the window of the app as the parent of what the system needs to show while it clears.
    static void clearData(const Kinds& kinds, const std::string& dataFolder, std::uint64_t window, Done done);

  private:
    struct State;

    std::shared_ptr<State> state;
};

} // namespace webview_plugin
