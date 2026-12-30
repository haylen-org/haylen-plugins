#pragma once

#include <stdexcept>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace webview_plugin {

// A call that the engine part refuses, which answers the promise of the Lua API with its sentence, its code, such as `unsupported`, and in `data` what the code needs, such as `missing`.
class WebViewFailure final : public std::runtime_error {
  public:
    WebViewFailure(const std::string& message, std::string value, nlohmann::json details = nullptr) : std::runtime_error(message), code(std::move(value)), data(std::move(details)) {}

    [[nodiscard]] const std::string& getCode() const noexcept {
        return code;
    }

    [[nodiscard]] const nlohmann::json& getData() const noexcept {
        return data;
    }

  private:
    std::string code;
    nlohmann::json data;
};

} // namespace webview_plugin
