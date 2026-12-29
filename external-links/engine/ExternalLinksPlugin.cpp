#include "ExternalLinksPlugin.hpp"

#include <utility>

#include <nlohmann/json.hpp>

namespace external_links_plugin {

ExternalLinksPlugin::ExternalLinksPlugin(ExternalLinksBridge value) : bridge(std::move(value)) {}

// The engine hands JSON text, which the plugin reads without exceptions.
void ExternalLinksPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view text(call.params.data, call.params.size);
    const nlohmann::json params = nlohmann::json::parse(text, nullptr, false);
    const auto found = params.find("url");
    if (!params.is_object() || found == params.end() || !found->is_string()) {
        fail(call.id, "The method \"externalLinks.openAsync\" needs the url as a string.", "invalidUrl");
        return;
    }

    const std::uint64_t id = call.id;
    const std::string url = found->get<std::string>();
    // clang-format off
    opener.open(url, [this, id, url](LinkOpener::Answer result) {
        answer(id, url, result);
    });
    // clang-format on
}

void ExternalLinksPlugin::cancel(std::uint64_t) const {}

void ExternalLinksPlugin::answer(std::uint64_t call, const std::string& url, LinkOpener::Answer result) const {
    switch (result) {
    case LinkOpener::Answer::Opened: {
        const std::string text = nlohmann::json(true).dump();
        bridge.resolve(call, true, text);
        return;
    }
    case LinkOpener::Answer::NotAUrl:
        fail(call, "The text \"" + url + "\" is not a url.", "unsupported");
        return;
    case LinkOpener::Answer::NoApp:
        fail(call, "No app on this device opens \"" + url + "\".", "unsupported");
        return;
    case LinkOpener::Answer::MissingCommand:
        fail(call, "The url \"" + url + "\" cannot open, because the command \"xdg-open\" of the desktop is missing.", "unsupported");
        return;
    case LinkOpener::Answer::NoResources:
        fail(call, "The url \"" + url + "\" cannot open, because the system has no resources left to start \"xdg-open\".", "unsupported");
        return;
    }
}

void ExternalLinksPlugin::fail(std::uint64_t call, const std::string& message, std::string_view code) const {
    const nlohmann::json failure = {{"message", message}, {"code", code}};
    const std::string text = failure.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    bridge.resolve(call, false, text);
}

} // namespace external_links_plugin
