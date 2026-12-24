#include "ArCorePlatform.hpp"

#include "ArCoreInquiry.hpp"
#include "ArCoreTracker.hpp"

namespace augmented_reality_plugin {

std::unique_ptr<ArPlatform> ArPlatform::create(HaylenObject handles) {
    return std::make_unique<ArCorePlatform>(handles);
}

std::unique_ptr<ArInquiry> ArCorePlatform::askSupport() {
    return std::make_unique<ArCoreInquiry>(java, "askSupport");
}

std::unique_ptr<ArInquiry> ArCorePlatform::askAccess() {
    return std::make_unique<ArCoreInquiry>(java, "askAccess");
}

std::unique_ptr<ArTracker> ArCorePlatform::start(ArFeatures& features) {
    return std::make_unique<ArCoreTracker>(java, features);
}

} // namespace augmented_reality_plugin
