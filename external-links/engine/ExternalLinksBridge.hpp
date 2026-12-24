#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "ExternalLinksReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace external_links_plugin {

// The way back to the app through the replies of the engine that the part joined, from any thread, until that engine stops.
class ExternalLinksBridge final {
  public:
    explicit ExternalLinksBridge(std::shared_ptr<ExternalLinksReplies> value);

    // Answers a call of the app once, with JSON text.
    void resolve(std::uint64_t call, bool ok, std::string_view json) const;

  private:
    [[nodiscard]] static HaylenString text(std::string_view value);

    std::shared_ptr<ExternalLinksReplies> replies;
};

} // namespace external_links_plugin
