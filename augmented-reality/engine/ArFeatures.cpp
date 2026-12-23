#include "ArFeatures.hpp"

#include <algorithm>
#include <string>

#include "ArFailure.hpp"

namespace augmented_reality {

void ArFeatures::add(std::string_view name, bool required) {
    const auto known = std::ranges::find(kNames, name);
    if (known == kNames.end()) {
        if (required) {
            throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, "The plugin \"augmented-reality\" has no feature \"" + std::string(name) + "\", which the session requires.");
        }

        return;
    }

    if (!has(*known)) {
        enabled.push_back(*known);
    }

    if (required) {
        needed.push_back(*known);
    }
}

void ArFeatures::refuse(std::string_view name, std::string_view reason) {
    if (std::ranges::find(needed, name) != needed.end()) {
        throw ArFailure(HAYLEN_RESULT_UNSUPPORTED, std::string(reason));
    }

    std::erase(enabled, name);
}

bool ArFeatures::has(std::string_view name) const noexcept {
    return std::ranges::find(enabled, name) != enabled.end();
}

} // namespace augmented_reality
