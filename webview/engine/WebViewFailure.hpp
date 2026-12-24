#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace webview_plugin {

// A call that the engine part refuses, which answers the promise of the Lua API with its sentence and its code, such as `unsupported`.
class WebViewFailure final : public std::runtime_error {
  public:
    WebViewFailure(const std::string& message, std::string value) : std::runtime_error(message), code(std::move(value)) {}

    [[nodiscard]] const std::string& getCode() const noexcept {
        return code;
    }

  private:
    std::string code;
};

} // namespace webview_plugin
