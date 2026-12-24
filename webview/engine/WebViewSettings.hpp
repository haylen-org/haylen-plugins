#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace webview_plugin {

// The settings of one web view, which the Lua module checked and hands the view in the parameters of its node: the page to open, the origins that the view opens, what happens to the others, the transparent background, the folder of the data of the pages and the script that gives every page `window.haylen`.
class WebViewSettings final {
  public:
    // An origin that the view opens, with its subdomains when `subdomains` is true.
    struct Origin {
        std::string scheme;
        std::string host;
        std::optional<int> port;
        bool subdomains = false;
    };

    // The parts of an address that the list compares.
    struct Address {
        std::string scheme;
        std::string host;
        std::optional<int> port;
    };

    explicit WebViewSettings(const nlohmann::json& params);

    // Whether the view opens the address itself: the pages of the package and of the text of a page always, and the addresses of the web that `allow` holds, or every one without a list. The address `packageOrigin` names the origin of the files of the package on the platform.
    [[nodiscard]] bool allows(std::string_view url, std::string_view packageOrigin) const;

    // The scheme, host and port of an address, with the scheme and the host in lowercase.
    [[nodiscard]] static Address parse(std::string_view url);

    // A JavaScript string literal of a text, through the JSON writer, which escapes every character that a literal needs.
    [[nodiscard]] static std::string literal(std::string_view text);

    nlohmann::json page;
    std::optional<std::vector<Origin>> allow;
    bool opensExternal = true;
    bool transparent = false;
    std::string dataFolder;
    std::string script;
};

} // namespace webview_plugin
