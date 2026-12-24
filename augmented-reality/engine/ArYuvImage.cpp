#include "ArYuvImage.hpp"

#include <algorithm>

#include "ArFailure.hpp"

namespace augmented_reality_plugin {

// The factors of BT.601 are whole numbers of 1/65536, so a pixel takes no floating point.
void ArYuvImage::toRgba(std::vector<std::uint8_t>& pixels) const {
    const std::size_t columns = width;
    const std::size_t rows = height;
    require(luma, columns, rows);
    require(blue, (columns + 1) / 2, (rows + 1) / 2);
    require(red, (columns + 1) / 2, (rows + 1) / 2);

    constexpr int kHalf = 1 << 15;
    pixels.resize(columns * rows * 4);
    std::uint8_t* pixel = pixels.data();
    for (std::size_t row = 0; row < rows; ++row) {
        const auto lumaRow = luma.bytes.subspan(row * luma.stride);
        const auto blueRow = blue.bytes.subspan(row / 2 * blue.stride);
        const auto redRow = red.bytes.subspan(row / 2 * red.stride);
        for (std::size_t column = 0; column < columns; ++column) {
            const int y = lumaRow[column * luma.step] * (1 << 16) + kHalf;
            const int u = blueRow[column / 2 * blue.step] - 128;
            const int v = redRow[column / 2 * red.step] - 128;
            pixel[0] = clamp((y + 91881 * v) >> 16);
            pixel[1] = clamp((y - 22554 * u - 46802 * v) >> 16);
            pixel[2] = clamp((y + 116130 * u) >> 16);
            pixel[3] = 255;
            pixel += 4;
        }
    }
}

void ArYuvImage::require(const Plane& plane, std::size_t columns, std::size_t rows) {
    if (columns == 0 || rows == 0 || plane.bytes.size() < (rows - 1) * plane.stride + (columns - 1) * plane.step + 1) {
        throw ArFailure(HAYLEN_RESULT_FAILED, "The camera handed out an image without all of its pixels.");
    }
}

std::uint8_t ArYuvImage::clamp(int value) noexcept {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

} // namespace augmented_reality_plugin
