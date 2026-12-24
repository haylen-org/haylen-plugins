#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <vector>

#include "../engine/ArFailure.hpp"
#include "../engine/ArYuvImage.hpp"

namespace augmented_reality_plugin {

class ArYuvImageTest : public testing::Test {
  protected:
    // An image of three by two pixels whose colors share one plane, two bytes apart, with room at the end of every row but the last.
    static constexpr std::uint8_t kNone = 9;
    std::vector<std::uint8_t> luma{0, 255, 76, kNone, 128, 128, 29};
    std::vector<std::uint8_t> colors{128, 128, 85, 255};

    [[nodiscard]] ArYuvImage getImage() const {
        const std::span<const std::uint8_t> shared(colors);
        return {.width = 3, .height = 2, .luma = {.bytes = luma, .stride = 4, .step = 1}, .blue = {.bytes = shared.first(3), .stride = 4, .step = 2}, .red = {.bytes = shared.subspan(1), .stride = 4, .step = 2}};
    }
};

TEST_F(ArYuvImageTest, WritesTheColorsOfTheImage) {
    std::vector<std::uint8_t> pixels;
    getImage().toRgba(pixels);
    ASSERT_EQ(pixels.size(), 24U);
    EXPECT_EQ(std::vector<std::uint8_t>(pixels.begin(), pixels.begin() + 8), (std::vector<std::uint8_t>{0, 0, 0, 255, 255, 255, 255, 255}));

    // The brightness and the colors of the third pixel are those of pure red.
    EXPECT_NEAR(pixels[8], 255, 2);
    EXPECT_NEAR(pixels[9], 0, 2);
    EXPECT_NEAR(pixels[10], 0, 2);
    EXPECT_EQ(pixels[12], 128);
    EXPECT_EQ(pixels[13], 128);
}

TEST_F(ArYuvImageTest, RefusesAnImageWithoutAllOfItsPixels) {
    luma.pop_back();
    std::vector<std::uint8_t> pixels;
    EXPECT_THROW(getImage().toRgba(pixels), ArFailure);
}

} // namespace augmented_reality_plugin
