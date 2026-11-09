#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "LinkOpener.hpp"
#include "LinksBridge.hpp"

namespace links {

// The desktop half of the Links plugin on macOS, Windows and Linux, which answers `links.open`. Its handler runs on the frame thread, and `LinkOpener` may answer from any thread.
class LinksPlugin final {
  public:
    static constexpr std::array<std::string_view, 1> kMethods{"links.open"};

    explicit LinksPlugin(LinksBridge value);

    // Answers `links.open` with `true` once an app took the url, or fails with the code `unsupported` and the reason.
    void handle(const HaylenPlatformNativeCallsCall& call);
    // The system opens a url without a way to give it up.
    void cancel(std::uint64_t call) const;

  private:
    void answer(std::uint64_t call, const std::string& url, LinkOpener::Answer result) const;
    void fail(std::uint64_t call, const std::string& message, std::string_view code) const;

    LinksBridge bridge;
};

} // namespace links
