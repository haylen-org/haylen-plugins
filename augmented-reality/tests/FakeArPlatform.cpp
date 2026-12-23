#include "FakeArPlatform.hpp"

namespace augmented_reality {

std::unique_ptr<ArPlatform> ArPlatform::create(HaylenObject) {
    return std::make_unique<FakeArPlatform>();
}

} // namespace augmented_reality
