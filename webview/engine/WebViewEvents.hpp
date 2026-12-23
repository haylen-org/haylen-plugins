#pragma once

#include <string_view>

#include <nlohmann/json.hpp>

#include "haylen/contract/HaylenContract.h"

namespace webview {

// The callback of one native view, which tells the node of the view what happens to it on the frame thread: the events of the plugin, that the view shows, a failure and the focus of the keyboard that it takes, loses or lets go past its controls. It releases the callback once with itself.
class WebViewEvents final {
  public:
    explicit WebViewEvents(HaylenCallback value);
    ~WebViewEvents();

    WebViewEvents(const WebViewEvents&) = delete;
    WebViewEvents& operator=(const WebViewEvents&) = delete;

    // Sends the event `name` of the plugin with its JSON, which the app hears on the node as `nativeEvent`.
    void send(std::string_view name, const nlohmann::json& data) const;
    void ready() const;
    void fail(std::string_view message) const;
    // Tells that the page took the focus of the keyboard, such as with a click, so the node takes the focus of its GUI.
    void focused() const;
    void blurred() const;
    // Tells that the focus left the controls of the view forward, past its last control, or backward, before its first.
    void focusLeft(bool forward) const;

  private:
    void report(std::uint32_t kind, std::string_view name, std::string_view data, std::string_view text) const;

    HaylenCallback callback;
};

} // namespace webview
