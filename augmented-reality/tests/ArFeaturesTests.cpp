#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "../engine/ArFailure.hpp"
#include "../engine/ArFeatures.hpp"

namespace augmented_reality_plugin {

class ArFeaturesTest : public testing::Test {
  protected:
    static constexpr std::string_view kReason = "The device runs one of them at once.";

    ArFeatures features;
};

TEST_F(ArFeaturesTest, KeepsTheFirstOfTwoThatTheAppRequiresAlike) {
    features.add(ArFeatures::kFace, false);
    features.add(ArFeatures::kBody, false);
    features.separate(ArFeatures::kBody, ArFeatures::kFace, kReason);
    EXPECT_TRUE(features.has(ArFeatures::kBody));
    EXPECT_FALSE(features.has(ArFeatures::kFace));
}

TEST_F(ArFeaturesTest, KeepsTheOneOfTwoThatTheAppRequires) {
    features.add(ArFeatures::kFace, true);
    features.add(ArFeatures::kBody, false);
    features.separate(ArFeatures::kBody, ArFeatures::kFace, kReason);
    EXPECT_TRUE(features.has(ArFeatures::kFace));
    EXPECT_FALSE(features.has(ArFeatures::kBody));
}

TEST_F(ArFeaturesTest, RefusesTwoThatTheAppRequiresAndLeavesOneAlone) {
    features.add(ArFeatures::kBody, true);
    features.separate(ArFeatures::kBody, ArFeatures::kFace, kReason);
    EXPECT_TRUE(features.has(ArFeatures::kBody));

    features.add(ArFeatures::kFace, true);
    try {
        features.separate(ArFeatures::kBody, ArFeatures::kFace, kReason);
        FAIL() << "The session took both features.";
    } catch (const ArFailure& failure) {
        EXPECT_EQ(failure.getCode(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_EQ(std::string(failure.what()), kReason);
    }
}

} // namespace augmented_reality_plugin
