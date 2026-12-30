#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "SystemDialogsReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace system_dialogs_plugin {

// The way back to the app, whose every method may run on any thread. It answers the calls with the JSON that the Lua API reads: the button of a message counted from 1, the opened files, the saved file, the picked folder, `null` for a dialog that the person dismissed, or a failure. The engine drops an answer to a call that the app gave up.
class SystemDialogsBridge final {
  public:
    // The services of the engine that the engine part hands the bridge.
    struct Services {
        HaylenObject nativeHandles{};
    };

    struct File {
        std::string name;
        std::string path;
    };

    SystemDialogsBridge(std::shared_ptr<SystemDialogsReplies> engine, const Services& value);

    void button(std::uint64_t call, std::size_t number) const;
    void files(std::uint64_t call, const std::vector<File>& picked) const;
    void saved(std::uint64_t call, const File& file) const;
    void folder(std::uint64_t call, std::string_view path) const;
    void dismissed(std::uint64_t call) const;
    void fail(std::uint64_t call, std::string_view code, std::string_view message, const nlohmann::json& data = nullptr) const;

    // Whether the app has a window of its own, which a dedicated server and an embedded app never have.
    [[nodiscard]] bool hasOwnWindow() const;
    // The handles of the window of the app, whose `window` is 0 while no window is open.
    [[nodiscard]] HaylenPlatformNativeHandlesHandles getHandles() const;

  private:
    using Json = nlohmann::json;

    void resolve(std::uint64_t call, bool ok, const Json& value) const;
    [[nodiscard]] static Json describe(const File& file);

    std::shared_ptr<SystemDialogsReplies> replies;
    Services services;
};

} // namespace system_dialogs_plugin
