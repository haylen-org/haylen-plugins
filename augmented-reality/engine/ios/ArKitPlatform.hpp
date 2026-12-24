#pragma once

#include <memory>
#include <string_view>

#include "../ArPlatform.hpp"

namespace augmented_reality_plugin {

// ARKit, the augmented reality of iOS and iPadOS.
class ArKitPlatform final : public ArPlatform {
  public:
    explicit ArKitPlatform(HaylenObject windowHandles) noexcept : handles(windowHandles) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "arKit";
    }

    [[nodiscard]] std::unique_ptr<ArInquiry> askSupport() override;
    [[nodiscard]] std::unique_ptr<ArInquiry> askAccess() override;
    [[nodiscard]] std::unique_ptr<ArTracker> start(ArFeatures& features) override;

  private:
    HaylenObject handles;
};

} // namespace augmented_reality_plugin
