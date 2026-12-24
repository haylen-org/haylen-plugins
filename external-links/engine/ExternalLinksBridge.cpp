#include "ExternalLinksBridge.hpp"

#include <utility>

namespace external_links_plugin {

ExternalLinksBridge::ExternalLinksBridge(std::shared_ptr<ExternalLinksReplies> value) : replies(std::move(value)) {}

void ExternalLinksBridge::resolve(std::uint64_t call, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    replies->resolve(reply);
}

HaylenString ExternalLinksBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace external_links_plugin
