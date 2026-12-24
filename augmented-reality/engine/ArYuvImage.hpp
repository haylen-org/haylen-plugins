#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace augmented_reality_plugin {

// An image of the camera of 8 bits in three planes, its brightness and, at half its size, its two colors, as Android hands it to code that reads it with the processor.
struct ArYuvImage final {
    // The bytes of a plane, whose rows lie `stride` bytes and whose values in a row lie `step` bytes apart. The last row may end right after its last value.
    struct Plane {
        std::span<const std::uint8_t> bytes;
        std::size_t stride = 0;
        std::size_t step = 1;
    };

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    Plane luma;
    Plane blue;
    Plane red;

    // Writes the image in RGBA without room between its rows, by the full range of BT.601, which the images of the cameras of Android take. Throws an `ArFailure` for planes that are too small for the image.
    void toRgba(std::vector<std::uint8_t>& pixels) const;

  private:
    static void require(const Plane& plane, std::size_t columns, std::size_t rows);
    [[nodiscard]] static std::uint8_t clamp(int value) noexcept;
};

} // namespace augmented_reality_plugin
