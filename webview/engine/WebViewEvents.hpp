#pragma once

#include <string_view>

#include <nlohmann/json.hpp>

#include "WebViewBridge.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"

namespace webview_plugin {

// The callback of one native view, which tells the node of the view what happens to it on the frame thread: the events of the plugin, that the view shows, a failure and the focus of the keyboard that it takes, loses or lets go past its controls. The systems of the pages call it from their own code, which carries no exception, so a failure of a listener goes to the log.
class WebViewEvents final {
  public:
    WebViewEvents(WebViewBridge log, HaylenCallback events);

    // Sends the event `name` of the plugin with its JSON, which the app hears on the node as `nativeEvent`.
    void send(std::string_view name, const nlohmann::json& data) const;
    void ready() const;
    void fail(std::string_view code, std::string_view message) const;
    // Tells that the page took the focus of the keyboard, such as with a click, so the node takes the focus of its GUI.
    void focused() const;
    void blurred() const;
    // Tells that the focus left the controls of the view forward, past its last control, or backward, before its first.
    void focusLeft(bool forward) const;

  private:
    void report(std::uint32_t kind, std::string_view name, std::string_view data, std::string_view code, std::string_view message) const;

    WebViewBridge bridge;
    haylen::core::ContractCallback callback;
};

} // namespace webview_plugin
