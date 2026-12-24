#include <gtest/gtest.h>

#include <array>
#include <numbers>

#include "../engine/ArLight.hpp"

namespace augmented_reality_plugin {

class ArLightTest : public testing::Test {
  protected:
    static HaylenColor getColor(float kelvin) {
        return ArLight::fromExposure(1000.0F, kelvin).ambientColor;
    }
};

TEST_F(ArLightTest, GivesDaylightWhiteALampOrangeAndTheShadeBlue) {
    const HaylenColor daylight = getColor(6500.0F);
    EXPECT_NEAR(daylight.r, 1.0F, 0.001F);
    EXPECT_NEAR(daylight.g, 1.0F, 0.001F);
    EXPECT_NEAR(daylight.b, 1.0F, 0.001F);

    // A light bulb of 2700 kelvin is near (255, 169, 87) in sRGB next to a white of 6500 kelvin.
    const HaylenColor lamp = getColor(2700.0F);
    EXPECT_FLOAT_EQ(lamp.r, 1.0F);
    EXPECT_NEAR(lamp.g, 0.66F, 0.04F);
    EXPECT_NEAR(lamp.b, 0.34F, 0.06F);

    const HaylenColor shade = getColor(10000.0F);
    EXPECT_FLOAT_EQ(shade.b, 1.0F);
    EXPECT_LT(shade.r, shade.g);
    EXPECT_LT(shade.g, shade.b);
}

// The colors come from a fit of three pieces, whose ends meet.
TEST_F(ArLightTest, ChangesItsColorWithoutAStep) {
    for (const float kelvin : {2222.0F, 4000.0F}) {
        const HaylenColor below = getColor(kelvin - 1.0F);
        const HaylenColor above = getColor(kelvin + 1.0F);
        EXPECT_NEAR(below.g, above.g, 0.01F);
        EXPECT_NEAR(below.b, above.b, 0.01F);
    }
}

// Both systems give a room whose white the camera shows as white the same illuminance.
TEST_F(ArLightTest, GivesARoomOfWhiteTheIlluminanceOfWhite) {
    EXPECT_FLOAT_EQ(ArLight::fromExposure(1000.0F, 6500.0F).ambientIntensity, ArPublisher::kWhiteIlluminance);

    std::array<float, 27> coefficients{};
    coefficients[0] = coefficients[1] = coefficients[2] = 1.0F / 0.282095F;
    const ArPublisher::Light room = ArLight::fromHarmonics({0.0F, 1.0F, 0.0F}, {}, coefficients);
    EXPECT_NEAR(room.ambientIntensity, ArPublisher::kWhiteIlluminance, 0.01F);
    EXPECT_FLOAT_EQ(room.ambientColor.g, 1.0F);
    EXPECT_FLOAT_EQ(room.mainIntensity, 0.0F);
}

// ARCore names the way to the strongest light, and holds a light from above in a negative second harmonic.
TEST_F(ArLightTest, TurnsTheLightOfARCoreIntoTheOneOfTheEngine) {
    std::array<float, 27> coefficients{};
    coefficients[3] = -2.0F;
    coefficients[12] = 3.0F;
    const ArPublisher::Light light = ArLight::fromHarmonics({0.0F, 1.0F, 0.0F}, {2.0F, 1.0F, 0.0F}, coefficients);
    const float white = ArPublisher::kWhiteIlluminance / std::numbers::pi_v<float>;
    EXPECT_NEAR(light.mainIntensity, 2.0F * white, 0.01F);
    EXPECT_FLOAT_EQ(light.mainColor.r, 1.0F);
    EXPECT_NEAR(light.mainColor.g, 0.735F, 0.001F);
    EXPECT_FLOAT_EQ(light.mainColor.b, 0.0F);
    EXPECT_FLOAT_EQ(light.mainDirection.y, -1.0F);
    ASSERT_TRUE(light.harmonics.has_value());
    EXPECT_NEAR((*light.harmonics)[1].x, 2.0F * white, 0.01F);
    EXPECT_NEAR((*light.harmonics)[4].x, 3.0F * white, 0.01F);
}

} // namespace augmented_reality_plugin
