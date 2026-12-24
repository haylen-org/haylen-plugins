#include "ArHarmonics.hpp"

namespace augmented_reality_plugin {

// The first band is a vector and the second one a symmetric matrix of the direction, so the turn carries both as it carries any vector and matrix, one color at a time.
ArHarmonics::Coefficients ArHarmonics::rotate(const Coefficients& light, const ArPose& turn) noexcept {
    Coefficients result = light;
    const std::array<HaylenVec3, 3> axes{turn.rotate({1.0F, 0.0F, 0.0F}), turn.rotate({0.0F, 1.0F, 0.0F}), turn.rotate({0.0F, 0.0F, 1.0F})};
    for (float HaylenVec3::* color : {&HaylenVec3::x, &HaylenVec3::y, &HaylenVec3::z}) {
        const HaylenVec3 vector = turn.rotate({light[3].*color, light[1].*color, light[2].*color});
        result[1].*color = vector.y;
        result[2].*color = vector.z;
        result[3].*color = vector.x;

        const float xy = kSecond * light[4].*color;
        const float yz = kSecond * light[5].*color;
        const float xz = kSecond * light[7].*color;
        const float xx = kSecond * light[8].*color - kAxis * light[6].*color;
        const float yy = -kSecond * light[8].*color - kAxis * light[6].*color;
        const float zz = 2.0F * kAxis * light[6].*color;
        const std::array<HaylenVec3, 3> rows{{{xx, xy, xz}, {xy, yy, yz}, {xz, yz, zz}}};

        // The matrix of the turned light holds the products of the rows of the turn with the matrix of the light.
        const auto along = [&axes](float HaylenVec3::* part) { return HaylenVec3{axes[0].*part, axes[1].*part, axes[2].*part}; };
        const auto turned = [&rows, &along](float HaylenVec3::* row, float HaylenVec3::* column) {
            const HaylenVec3 right = along(column);
            const HaylenVec3 product{ArPose::dot(rows[0], right), ArPose::dot(rows[1], right), ArPose::dot(rows[2], right)};
            return ArPose::dot(along(row), product);
        };
        result[4].*color = turned(&HaylenVec3::x, &HaylenVec3::y) / kSecond;
        result[5].*color = turned(&HaylenVec3::y, &HaylenVec3::z) / kSecond;
        result[6].*color = turned(&HaylenVec3::z, &HaylenVec3::z) / (2.0F * kAxis);
        result[7].*color = turned(&HaylenVec3::x, &HaylenVec3::z) / kSecond;
        result[8].*color = (turned(&HaylenVec3::x, &HaylenVec3::x) - turned(&HaylenVec3::y, &HaylenVec3::y)) / (2.0F * kSecond);
    }

    return result;
}

} // namespace augmented_reality_plugin
