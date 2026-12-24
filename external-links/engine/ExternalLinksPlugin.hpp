#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "ExternalLinksBridge.hpp"
#include "LinkOpener.hpp"

namespace external_links_plugin {

// The desktop half of the External Links plugin on macOS, Windows and Linux, which answers `external-links.open`. Its handler runs on the frame thread, and `LinkOpener` may answer from any thread.
class ExternalLinksPlugin final {
  public:
    static constexpr std::array<std::string_view, 1> kMethods{"external-links.open"};

    explicit ExternalLinksPlugin(ExternalLinksBridge value);

    // Answers `external-links.open` with `true` once an app took the url, or fails with the code `unsupported` and the reason.
    void handle(const HaylenPlatformNativeCallsCall& call);
    // The system opens a url without a way to give it up.
    void cancel(std::uint64_t call) const;

  private:
    void answer(std::uint64_t call, const std::string& url, LinkOpener::Answer result) const;
    void fail(std::uint64_t call, const std::string& message, std::string_view code) const;

    ExternalLinksBridge bridge;
    LinkOpener opener;
};

} // namespace external_links_plugin
