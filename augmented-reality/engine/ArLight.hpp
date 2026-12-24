#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>

#include "ArPublisher.hpp"

namespace augmented_reality_plugin {

// Turns what a system measures of the light of a room into the light of the engine, in lux with colors in sRGB.
class ArLight final {
  public:
    // The light that ARKit measures by the exposure of the camera, 1000 for a room whose white the camera shows as white, and by the balance of its white in kelvin, 6500 for daylight. It tells no direction, so the light comes from every side.
    [[nodiscard]] static ArPublisher::Light fromExposure(float intensity, float kelvin) noexcept;

    // The light that ARCore learns from the image of the camera, whose white is 1: the direction to the strongest light with its red, green and blue, and the nine spherical harmonics of the light from every other side, whose signs follow the phase of Condon and Shortley.
    [[nodiscard]] static ArPublisher::Light fromHarmonics(HaylenVec3 toMain, HaylenVec3 main, const std::array<float, 27>& coefficients) noexcept;

  private:
    // A light split into its strength and its color, whose brightest channel is 1.
    struct Split {
        float strength = 0.0F;
        HaylenColor color{1.0F, 1.0F, 1.0F, 1.0F};
    };

    static constexpr float kDaylight = 6500.0F;

    [[nodiscard]] static Split split(HaylenVec3 light) noexcept;
    [[nodiscard]] static HaylenVec3 getGlow(float kelvin) noexcept;
    [[nodiscard]] static float encode(float value) noexcept;
};

} // namespace augmented_reality_plugin
