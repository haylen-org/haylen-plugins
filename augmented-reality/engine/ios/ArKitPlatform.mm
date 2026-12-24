#include "ArKitPlatform.hpp"

#include "ArKitAccess.hpp"
#include "ArKitTracker.hpp"

namespace augmented_reality_plugin {

std::unique_ptr<ArPlatform> ArPlatform::create(HaylenObject handles) {
    return std::make_unique<ArKitPlatform>(handles);
}

std::unique_ptr<ArInquiry> ArKitPlatform::askSupport() {
    return std::make_unique<ArKitAccess>(false);
}

std::unique_ptr<ArInquiry> ArKitPlatform::askAccess() {
    return std::make_unique<ArKitAccess>(true);
}

std::unique_ptr<ArTracker> ArKitPlatform::start(ArFeatures& features) {
    return std::make_unique<ArKitTracker>(handles, features);
}

} // namespace augmented_reality_plugin
