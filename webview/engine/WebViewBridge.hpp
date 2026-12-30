#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "WebViewReplies.hpp"
#include "haylen/contract/HaylenContract.h"

namespace webview_plugin {

// The answers of the plugin to its engine and its failures in the log of the process. Every copy speaks to the same engine, so a callback of a page holds one of its own.
class WebViewBridge final {
  public:
    WebViewBridge(std::shared_ptr<WebViewReplies> engine, HaylenObject processLog);

    void succeed(std::uint64_t call, const nlohmann::json& value) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code, const nlohmann::json& data = nullptr) const;

    // Writes a failure that no caller hears to the log of the engine.
    void logError(std::string_view message) const noexcept;

  private:
    void resolve(std::uint64_t call, bool ok, const nlohmann::json& value) const;
    [[nodiscard]] static HaylenString text(std::string_view value);

    std::shared_ptr<WebViewReplies> replies;
    HaylenObject log;
};

} // namespace webview_plugin
