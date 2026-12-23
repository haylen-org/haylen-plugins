#include "ShareAnswer.hpp"

#include <string>

namespace share_sheet {

const ShareSheetBridge* ShareAnswer::bridge = nullptr;

void ShareAnswer::use(const ShareSheetBridge& value) noexcept {
    bridge = &value;
}

void ShareAnswer::finish(std::uint64_t call, bool shared, std::string_view target) {
    Json result = {{"shared", shared}};
    if (shared && !target.empty()) {
        result["target"] = target;
    }
    resolve(call, true, result);
}

void ShareAnswer::fail(std::uint64_t call, std::string_view code, std::string_view message) {
    resolve(call, false, {{"message", message}, {"code", code}});
}

// The text may hold bytes that are not UTF-8, such as a name that the system reports, which the JSON replaces, since the text crosses into the engine.
void ShareAnswer::resolve(std::uint64_t call, bool ok, const Json& value) {
    const std::string text = value.dump(-1, ' ', false, Json::error_handler_t::replace);
    bridge->resolve(call, ok, text);
}

} // namespace share_sheet
