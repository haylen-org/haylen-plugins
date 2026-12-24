#pragma once

#include <memory>
#include <string_view>

#include "../ArPlatform.hpp"
#include "ArCoreJava.hpp"

namespace augmented_reality_plugin {

// ARCore, the augmented reality of Android, which Google Play Services for AR brings to the devices that Google certified.
class ArCorePlatform final : public ArPlatform {
  public:
    explicit ArCorePlatform(HaylenObject windowHandles) : java(std::make_shared<ArCoreJava>(windowHandles)) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "arCore";
    }

    [[nodiscard]] std::unique_ptr<ArInquiry> askSupport() override;
    [[nodiscard]] std::unique_ptr<ArInquiry> askAccess() override;
    [[nodiscard]] std::unique_ptr<ArTracker> start(ArFeatures& features) override;

  private:
    std::shared_ptr<ArCoreJava> java;
};

} // namespace augmented_reality_plugin
