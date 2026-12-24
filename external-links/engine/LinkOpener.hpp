#pragma once

#include <functional>
#include <memory>
#include <string>

namespace external_links_plugin {

// Opens urls with the app that the system picks for each: through the workspace of AppKit on macOS, the shell on Windows and the command `xdg-open` on Linux. The file `LinkOpener.mm` serves macOS, `LinkOpenerWindows.cpp` Windows and `LinkOpenerLinux.cpp` Linux.
class LinkOpener final {
  public:
    enum class Answer { Opened, NotAUrl, NoApp, MissingCommand, NoResources };

    LinkOpener();
    ~LinkOpener();
    LinkOpener(const LinkOpener&) = delete;
    LinkOpener& operator=(const LinkOpener&) = delete;

    // Opens the url, a UTF-8 text, and calls `reply` once with what the system answered, on the thread of the call or, on Linux, on a thread of its own, so the frame thread never waits for `xdg-open`. The end of the opener leaves every url that no app took yet to the system without an answer, and no reply runs after it.
    void open(std::string url, std::function<void(Answer)> reply);

  private:
    // The waits for the answers of the system, which the file of each system defines.
    struct System;

    std::unique_ptr<System> system;
};

} // namespace external_links_plugin
