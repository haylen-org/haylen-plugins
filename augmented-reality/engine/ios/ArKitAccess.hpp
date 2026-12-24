#pragma once

#include "../ArInquiry.hpp"

namespace augmented_reality_plugin {

// Whether the device runs ARKit and the person lets the app use the camera, which the system knows at any time.
class ArKitAccess final : public ArInquiry {
  public:
    // Asks the person for the camera the first time with `asking`, and then waits for the answer, while a question without it only tells that a session would ask.
    explicit ArKitAccess(bool asking);

    [[nodiscard]] Answer poll() override;

  private:
    [[nodiscard]] static Answer read();

    bool asks;
};

} // namespace augmented_reality_plugin
