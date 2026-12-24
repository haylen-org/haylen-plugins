#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <numbers>

#include "../engine/ArHarmonics.hpp"
#include "../engine/ArLens.hpp"
#include "../engine/ArPose.hpp"

namespace augmented_reality_plugin {

class ArPoseTest : public testing::Test {
  protected:
    static constexpr float kNear = 0.0001F;

    static ArPose turn(HaylenVec3 axis, float angle) {
        const HaylenVec3 unit = ArPose::normalize(axis);
        const float sine = std::sin(angle * 0.5F);
        return {{0.0F, 0.0F, 0.0F}, {unit.x * sine, unit.y * sine, unit.z * sine, std::cos(angle * 0.5F)}};
    }

    static void expectNear(HaylenVec3 value, HaylenVec3 expected) {
        EXPECT_NEAR(value.x, expected.x, kNear);
        EXPECT_NEAR(value.y, expected.y, kNear);
        EXPECT_NEAR(value.z, expected.z, kNear);
    }

    // The light that the harmonics hold along a direction, in the basis of the engine.
    static float evaluate(const ArHarmonics::Coefficients& light, HaylenVec3 d) {
        const std::array<float, 9> basis{0.282095F, 0.488603F * d.y, 0.488603F * d.z, 0.488603F * d.x, 1.092548F * d.x * d.y, 1.092548F * d.y * d.z, 0.315392F * (3.0F * d.z * d.z - 1.0F), 1.092548F * d.x * d.z, 0.546274F * (d.x * d.x - d.y * d.y)};
        float sum = 0.0F;
        for (std::size_t index = 0; index < basis.size(); ++index) {
            sum += basis[index] * light[index].x;
        }

        return sum;
    }
};

// Each turn makes another part of the quaternion the largest, which the reading of a matrix divides by.
TEST_F(ArPoseTest, ReadsTheTurnOfAMatrixWhateverItsAxis) {
    for (const HaylenVec3 axis : {HaylenVec3{1.0F, 0.2F, 0.1F}, HaylenVec3{0.1F, 1.0F, 0.2F}, HaylenVec3{0.2F, 0.1F, 1.0F}}) {
        for (const float angle : {0.3F, 3.0F}) {
            const ArPose turned = turn(axis, angle);
            const HaylenVec3 x = turned.rotate({1.0F, 0.0F, 0.0F});
            const HaylenVec3 y = turned.rotate({0.0F, 1.0F, 0.0F});
            const HaylenVec3 z = turned.rotate({0.0F, 0.0F, 1.0F});
            const ArPose read = ArPose::fromColumns({x.x, x.y, x.z, 0.0F, y.x, y.y, y.z, 0.0F, z.x, z.y, z.z, 0.0F, 4.0F, 5.0F, 6.0F, 1.0F});
            expectNear(read.getPosition(), {4.0F, 5.0F, 6.0F});
            expectNear(read.rotate({1.0F, 2.0F, 3.0F}), turned.rotate({1.0F, 2.0F, 3.0F}));
        }
    }
}

TEST_F(ArPoseTest, UndoesItselfWithItsInverse) {
    const ArPose pose({1.0F, 2.0F, 3.0F}, turn({1.0F, 1.0F, 0.0F}, 1.2F).getOrientation());
    const ArPose same = pose.inverse().compose(pose);
    expectNear(same.getPosition(), {0.0F, 0.0F, 0.0F});
    expectNear(same.rotate({1.0F, 2.0F, 3.0F}), {1.0F, 2.0F, 3.0F});
}

// The skeleton of a system rests in a T that looks along the positive z axis, with bones whose axes point anywhere, and a person in that pose who looks along the negative one has no turn.
TEST_F(ArPoseTest, CountsTheTurnOfAJointFromItsPoseInATee) {
    const ArPose rest({0.2F, 0.4F, 0.0F}, turn({0.3F, -1.0F, 0.6F}, 2.1F).getOrientation());
    const ArPose hips({1.0F, 0.9F, -2.0F}, turn({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float>).getOrientation());
    const ArPose still = hips.compose(rest).turnFrom(rest).turnAround();
    expectNear(still.getPosition(), {0.8F, 1.3F, -2.0F});
    expectNear(still.rotate({1.0F, 2.0F, 3.0F}), {1.0F, 2.0F, 3.0F});

    const ArPose raised = turn({0.0F, 0.0F, 1.0F}, 0.9F);
    const ArPose lifted = raised.compose(hips.compose(rest)).turnFrom(rest).turnAround();
    expectNear(lifted.rotate({1.0F, 0.0F, 0.0F}), raised.rotate({1.0F, 0.0F, 0.0F}));
    expectNear(lifted.rotate({0.0F, 0.0F, 1.0F}), raised.rotate({0.0F, 0.0F, 1.0F}));
}

// A device that lies flat looks at the table, and its upper edge says which way it points.
TEST_F(ArPoseTest, StandsUprightTheWayTheDeviceLooks) {
    const float quarter = std::numbers::pi_v<float> * 0.5F;
    const ArPose heading = turn({0.0F, 1.0F, 0.0F}, 0.7F);
    for (const float pitch : {0.0F, -0.8F, -quarter, quarter}) {
        const ArPose upright = heading.compose(turn({1.0F, 0.0F, 0.0F}, pitch)).upright();
        expectNear(upright.rotate({0.0F, 1.0F, 0.0F}), {0.0F, 1.0F, 0.0F});
        expectNear(upright.rotate({0.0F, 0.0F, -1.0F}), heading.rotate({0.0F, 0.0F, -1.0F}));
    }
}

// A ray down onto a table points no way along it, and one from the side points the hit away from the person.
TEST_F(ArPoseTest, StandsOnASurfaceAlongARay) {
    const float slanted = std::numbers::sqrt2_v<float> * 0.5F;
    const ArPose hit = ArPose::onSurface({1.0F, 2.0F, 3.0F}, {0.0F, 1.0F, 0.0F}, {slanted, -slanted, 0.0F});
    expectNear(hit.getPosition(), {1.0F, 2.0F, 3.0F});
    expectNear(hit.rotate({0.0F, 1.0F, 0.0F}), {0.0F, 1.0F, 0.0F});
    expectNear(hit.rotate({0.0F, 0.0F, -1.0F}), {1.0F, 0.0F, 0.0F});

    for (const HaylenVec3 normal : {HaylenVec3{0.0F, 1.0F, 0.0F}, HaylenVec3{0.0F, 0.0F, 1.0F}, HaylenVec3{-1.0F, 0.0F, 0.0F}}) {
        const ArPose met = ArPose::onSurface({0.0F, 0.0F, 0.0F}, normal, ArPose::scale(normal, -1.0F));
        expectNear(met.rotate({0.0F, 1.0F, 0.0F}), normal);
        EXPECT_NEAR(ArPose::getLength(met.rotate({0.0F, 0.0F, -1.0F})), 1.0F, kNear);
    }
}

TEST_F(ArPoseTest, ReadsTheEdgesOfALensThatIsOffItsMiddle) {
    const float left = -0.4F;
    const float right = 0.6F;
    const float top = 0.9F;
    const float bottom = -0.7F;
    const std::array<float, 16> projection{2.0F / (right - left), 0.0F, 0.0F, 0.0F, 0.0F, 2.0F / (top - bottom), 0.0F, 0.0F, (right + left) / (right - left), (top + bottom) / (top - bottom), -1.0F, -1.0F, 0.0F, 0.0F, -0.1F, 0.0F};
    const ArLens lens = ArLens::fromProjection(projection);
    EXPECT_NEAR(lens.left, left, kNear);
    EXPECT_NEAR(lens.right, right, kNear);
    EXPECT_NEAR(lens.top, top, kNear);
    EXPECT_NEAR(lens.bottom, bottom, kNear);
}

// The turned light holds along a turned direction what the light holds along the direction.
TEST_F(ArPoseTest, TurnsTheHarmonicsOfALight) {
    ArHarmonics::Coefficients light{};
    for (std::size_t index = 0; index < light.size(); ++index) {
        light[index].x = 0.3F * static_cast<float>(index + 1);
    }

    const ArPose turned = turn({0.3F, 1.0F, -0.5F}, 1.1F);
    const ArHarmonics::Coefficients result = ArHarmonics::rotate(light, turned);
    for (const HaylenVec3 direction : {HaylenVec3{1.0F, 0.0F, 0.0F}, HaylenVec3{0.0F, 1.0F, 0.0F}, HaylenVec3{0.6F, 0.0F, 0.8F}, HaylenVec3{0.48F, 0.6F, -0.64F}}) {
        EXPECT_NEAR(evaluate(result, turned.rotate(direction)), evaluate(light, direction), 0.001F);
    }
}

} // namespace augmented_reality_plugin
