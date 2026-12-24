#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>

#include "ArPose.hpp"

namespace augmented_reality_plugin {

// The nine spherical harmonics of the light from every side, in the order of the engine, each with its red, green and blue.
class ArHarmonics final {
  public:
    using Coefficients = std::array<HaylenVec3, 9>;

    // The harmonics of the same light seen from a space that the turn carries the light into.
    [[nodiscard]] static Coefficients rotate(const Coefficients& light, const ArPose& turn) noexcept;

  private:
    static constexpr float kFirst = 0.488603F;
    static constexpr float kSecond = 0.546274F;
    static constexpr float kAxis = 0.315392F;
};

} // namespace augmented_reality_plugin
