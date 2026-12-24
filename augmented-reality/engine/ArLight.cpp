#include "ArLight.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace augmented_reality_plugin {

ArPublisher::Light ArLight::fromExposure(float intensity, float kelvin) noexcept {
    const HaylenVec3 light = getGlow(kelvin);
    const HaylenVec3 white = getGlow(kDaylight);
    const Split color = split({light.x / white.x, light.y / white.y, light.z / white.z});
    ArPublisher::Light result;
    result.ambientIntensity = std::max(intensity, 0.0F) * ArPublisher::kWhiteIlluminance / 1000.0F;
    result.ambientColor = color.color;
    return result;
}

// A white surface sends out its illuminance divided by pi, so a room whose light the camera shows as 1 has the illuminance of white. The first harmonic alone gives the light from every side its middle.
ArPublisher::Light ArLight::fromHarmonics(HaylenVec3 toMain, HaylenVec3 main, const std::array<float, 27>& coefficients) noexcept {
    constexpr float kFirst = 0.282095F;
    constexpr float kRadiance = ArPublisher::kWhiteIlluminance / std::numbers::pi_v<float>;
    const Split sun = split(ArPose::scale(main, kRadiance));

    ArPublisher::Light result;
    result.mainIntensity = sun.strength;
    result.mainColor = sun.color;
    result.mainDirection = ArPose::scale(toMain, -1.0F);

    ArHarmonics::Coefficients& harmonics = result.harmonics.emplace();
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        const bool flipped = index == 1 || index == 3 || index == 5 || index == 7;
        const HaylenVec3 color{coefficients[index * 3], coefficients[index * 3 + 1], coefficients[index * 3 + 2]};
        harmonics[index] = ArPose::scale(color, flipped ? -kRadiance : kRadiance);
    }

    const Split room = split(ArPose::scale(harmonics.front(), kFirst * std::numbers::pi_v<float>));
    result.ambientIntensity = room.strength;
    result.ambientColor = room.color;
    return result;
}

ArLight::Split ArLight::split(HaylenVec3 light) noexcept {
    const float strongest = std::max({light.x, light.y, light.z});
    if (!(strongest > 0.0F)) {
        return {};
    }

    return {.strength = strongest, .color = {encode(light.x / strongest), encode(light.y / strongest), encode(light.z / strongest), 1.0F}};
}

// The color of a black body in linear sRGB at a luminance of 1, through the cubic fit of Kim and others of its place in the CIE 1931 diagram, which holds from 1667 to 25000 kelvin.
HaylenVec3 ArLight::getGlow(float kelvin) noexcept {
    const float t = 1000.0F / std::clamp(kelvin, 1667.0F, 25000.0F);
    const bool warm = t > 0.25F;
    const float x = warm ? ((-0.2661239F * t - 0.2343589F) * t + 0.8776956F) * t + 0.179910F : ((-3.0258469F * t + 2.1070379F) * t + 0.2226347F) * t + 0.240390F;
    const float glowing = ((-1.1063814F * x - 1.34811020F) * x + 2.18555832F) * x - 0.20219683F;
    const float lamp = ((-0.9549476F * x - 1.37418593F) * x + 2.09137015F) * x - 0.16748867F;
    const float sky = ((3.0817580F * x - 5.87338670F) * x + 3.75112997F) * x - 0.37001483F;
    const float y = !warm ? sky : t > 0.45F ? glowing : lamp;

    const float across = x / y;
    const float depth = (1.0F - x - y) / y;
    const HaylenVec3 color{3.2404542F * across - 1.5371385F - 0.4985314F * depth, -0.9692660F * across + 1.8760108F + 0.0415560F * depth, 0.0556434F * across - 0.2040259F + 1.0572252F * depth};
    return {std::max(color.x, 0.0F), std::max(color.y, 0.0F), std::max(color.z, 0.0F)};
}

float ArLight::encode(float value) noexcept {
    const float level = std::max(value, 0.0F);
    return level <= 0.0031308F ? level * 12.92F : 1.055F * std::pow(level, 1.0F / 2.4F) - 0.055F;
}

} // namespace augmented_reality_plugin
