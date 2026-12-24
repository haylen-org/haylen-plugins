#pragma once

#include <array>

namespace augmented_reality_plugin {

// The tangents of the angles of the edges of a view that looks along the negative `z` axis, negative to the left and below.
struct ArLens {
    float left = -1.0F;
    float right = 1.0F;
    float top = 1.0F;
    float bottom = -1.0F;

    // Reads the edges from a projection of four columns whose bottom row divides by the distance ahead, as OpenGL and Metal take it, whatever its planes of depth.
    [[nodiscard]] static ArLens fromProjection(const std::array<float, 16>& columns) noexcept {
        const float across = columns[0];
        const float upward = columns[5];
        const float shiftAcross = columns[8];
        const float shiftUpward = columns[9];
        return {.left = (shiftAcross - 1.0F) / across, .right = (shiftAcross + 1.0F) / across, .top = (shiftUpward + 1.0F) / upward, .bottom = (shiftUpward - 1.0F) / upward};
    }
};

} // namespace augmented_reality_plugin
