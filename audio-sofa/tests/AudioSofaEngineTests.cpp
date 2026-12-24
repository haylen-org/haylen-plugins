#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/test/FakeAssetsTypes.hpp"
#include "haylen/test/FakeAudioMixer.hpp"
#include "haylen/test/FakeCoreLifetimes.hpp"
#include "haylen/test/FakeCoreTypes.hpp"
#include "haylen/test/FakeIoPackageReader.hpp"
#include "haylen/test/FakePlatformDataViews.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/AudioSofaEngine.hpp"

namespace audio_sofa_plugin {

// Runs the engine part through its entry with the fakes of the services of an engine, and loads the SOFA files of `data` through the asset type that the part adds, as the asset manager of an engine loads them.
class AudioSofaEngineTest : public testing::Test {
  protected:
    static constexpr std::uint32_t kSetType = 12;
    static constexpr std::string_view kDamaged = "The file \"heads/listener.sofa\" is no SOFA file or is damaged. Save it again as a SOFA file of the convention \"SimpleFreeFieldHRIR\".";

    void SetUp() override {
        lifetimes.answers.create = [](const haylen::core::LifetimesClient::Options&) { return HaylenOwner{7}; };
        // clang-format off
        types.answers.add = [this](const haylen::core::TypesClient::Definition&, haylen::core::TypeAccessorsClient value) {
            accessors = value;
            return kSetType;
        };
        assetTypes.answers.add = [this](haylen::assets::TypeClient value, HaylenOwner owner) {
            type = value;
            typeOwner = owner;
            return HaylenHandle{1};
        };
        mixer.answers.getFormat = [this] { return haylen::audio::MixerClient::Format{.sampleRate = sampleRate, .channels = 2}; };
        mixer.answers.setHrtfSet = [this](std::span<const std::byte> data) { played.assign(data.begin(), data.end()); };

        dataViews.answers.allocate = [this](std::uint64_t size) {
            view.resize(static_cast<std::size_t>(size));
            return reinterpret_cast<varn_dataview*>(&view);
        };
        dataViews.answers.read = [this](varn_dataview*) { return std::span<const std::byte>(view); };
        reader.answers.getSize = [this] { return std::uint64_t{content.size()}; };
        reader.answers.read = [this](std::uint64_t offset, varn_dataview*) {
            const std::size_t count = std::min(view.size(), content.size() - static_cast<std::size_t>(offset));
            std::memcpy(view.data(), content.data() + offset, count);
            return std::uint64_t{count};
        };
        // clang-format on

        harness.provide(HAYLEN_CORE_LIFETIMES_SERVICE, lifetimes.getObject());
        harness.provide(HAYLEN_CORE_TYPES_SERVICE, types.getObject());
        harness.provide(HAYLEN_ASSETS_TYPES_SERVICE, assetTypes.getObject());
        harness.provide(HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, dataViews.getObject());
        harness.provide(HAYLEN_AUDIO_MIXER_SERVICE, mixer.getObject());
    }

    // Reads a file that `tools/make-files.py` wrote.
    static std::string readFile(const std::string& name) {
        std::ifstream stream("data/" + name, std::ios::binary);
        if (!stream) {
            throw std::runtime_error("The file \"data/" + name + "\" of the tests does not open. Run the tests from the folder \"tests\" of the plugin.");
        }

        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    // Changes the size of a dimension that the file claims, whose digits end the name of the dimension in the file, and leaves its values as they are.
    static std::string claimSize(std::string file, std::string_view size, std::string_view claimed) {
        constexpr std::string_view kDimension = "This is a netCDF dimension but not a netCDF variable.";
        constexpr std::size_t kDigits = 10;
        const std::string field = std::string(kDimension) + std::string(kDigits - size.size(), ' ') + std::string(size);
        const std::size_t place = file.find(field);
        if (place == std::string::npos) {
            throw std::runtime_error("The file of the tests holds no dimension of the size " + std::string(size) + ".");
        }

        file.replace(place + field.size() - claimed.size(), claimed.size(), claimed);
        return file;
    }

    haylen::assets::AssetClient load(std::string bytes) {
        content = std::move(bytes);
        return type.decode(reader.getClient(), {.path = "heads/listener.sofa"});
    }

    // Returns the sentence of a load that fails, which the app gets.
    std::string fail(std::string bytes) {
        try {
            load(std::move(bytes)).release();
        } catch (const haylen::core::ContractError& error) {
            return error.what();
        }

        return "The file loaded.";
    }

    // Reads a number of the set that the mixer took, a file of the `.hrtf` format, by its place among the numbers of four bytes.
    template <typename Number> [[nodiscard]] Number getNumber(std::size_t index) const {
        Number value{};
        std::memcpy(&value, std::span(played).subspan(index * sizeof(Number), sizeof(Number)).data(), sizeof(Number));
        return value;
    }

    std::uint32_t sampleRate = 48000;
    std::string content;
    std::vector<std::byte> view;
    std::vector<std::byte> played;
    haylen::core::TypeAccessorsClient accessors;
    haylen::assets::TypeClient type;
    HaylenOwner typeOwner = 0;
    haylen::test::FakeCoreLifetimes lifetimes;
    haylen::test::FakeCoreTypes types;
    haylen::test::FakeAssetsTypes assetTypes;
    haylen::test::FakePlatformDataViews dataViews;
    haylen::test::FakeAudioMixer mixer;
    haylen::test::FakeIoPackageReader reader;
    haylen::test::PluginHarness harness{&haylen_plugin_audio_sofa};
};

// The part adds its asset type under an owner of its own, which ends when the part stops.
TEST_F(AudioSofaEngineTest, AddsTheAssetTypeUntilTheEngineStops) {
    harness.start();
    ASSERT_TRUE(type.isPresent());
    EXPECT_EQ(type.describe().name, "audio-sofa.hrtfSet");
    EXPECT_EQ(typeOwner, 7U);

    harness.stop();
    EXPECT_EQ(lifetimes.calls, (std::vector<std::string_view>{"create", "end"}));
}

// A file at the rate of the audio keeps its samples, the later ear moves by its delay, and an azimuth to the left of SOFA is a negative one of the engine.
TEST_F(AudioSofaEngineTest, GivesTheResponsesOfAFileToTheMixer) {
    harness.start();
    const haylen::assets::AssetClient asset = load(readFile("head.sofa"));
    const HaylenInstance set = asset.getValue();
    EXPECT_EQ(set.type, kSetType);
    EXPECT_EQ(accessors.read(set, 0).getInteger(), 48000);
    EXPECT_EQ(accessors.read(set, 1).getInteger(), 18);
    EXPECT_EQ(accessors.read(set, 2).getInteger(), 4);

    static_cast<void>(accessors.invoke(set, 0, {}));
    constexpr std::size_t kHeader = 5;
    constexpr std::size_t kLength = 18;
    constexpr std::size_t kDirection = 2 + (2 * kLength);
    ASSERT_EQ(played.size(), (kHeader + (4 * kDirection)) * sizeof(float));
    EXPECT_EQ(std::memcmp(played.data(), "HRTF", 4), 0);
    EXPECT_EQ(getNumber<std::uint32_t>(2), 48000U);

    const std::size_t left = kHeader + kDirection;
    EXPECT_NEAR(getNumber<float>(left), -std::numbers::pi_v<float> / 2.0F, 1e-5F);
    EXPECT_FLOAT_EQ(getNumber<float>(left + 2 + 3), 0.25F);
    EXPECT_FLOAT_EQ(getNumber<float>(left + 2 + kLength + 3), 0.0F);
    EXPECT_FLOAT_EQ(getNumber<float>(left + 2 + kLength + 5), -0.25F);

    const std::size_t above = kHeader + (3 * kDirection);
    EXPECT_NEAR(getNumber<float>(above), std::numbers::pi_v<float> / 2.0F, 1e-5F);
    EXPECT_NEAR(getNumber<float>(above + 1), std::numbers::pi_v<float> / 4.0F, 1e-5F);
    asset.release();
}

// The responses and the delays of a file of another rate take the rate of the audio.
TEST_F(AudioSofaEngineTest, ResamplesTheResponsesToTheRateOfTheAudio) {
    sampleRate = 96000;
    harness.start();
    const haylen::assets::AssetClient asset = load(readFile("head.sofa"));

    EXPECT_EQ(accessors.read(asset.getValue(), 0).getInteger(), 96000);
    EXPECT_EQ(accessors.read(asset.getValue(), 1).getInteger(), 36);
    asset.release();
}

// A file cut in the middle and a file of another format fail with the one sentence that says how to save the file again.
TEST_F(AudioSofaEngineTest, RefusesADamagedFile) {
    harness.start();
    EXPECT_EQ(fail(readFile("damaged.sofa")), kDamaged);
    EXPECT_EQ(fail("This is no SOFA file."), kDamaged);
    EXPECT_EQ(fail({}), kDamaged);
}

// A file whose dimensions claim more values than it holds fails before anything reads past them, at the rate of the audio as at another rate.
TEST_F(AudioSofaEngineTest, RefusesAFileThatClaimsMoreValuesThanItHolds) {
    harness.start();
    EXPECT_EQ(fail(claimSize(readFile("head.sofa"), "16", "99")), kDamaged);
    EXPECT_EQ(fail(claimSize(readFile("head.sofa"), "4", "9000000")), kDamaged);
    EXPECT_EQ(fail(claimSize(readFile("head.sofa"), "16", "0")), kDamaged);
}

// A SOFA file of another convention holds no responses of a head, and the sentence names the convention to save.
TEST_F(AudioSofaEngineTest, RefusesAnotherConvention) {
    harness.start();
    EXPECT_EQ(fail(readFile("room.sofa")), "The file \"heads/listener.sofa\" holds no set of head responses that the plugin reads. Save it as a SOFA file of the convention \"SimpleFreeFieldHRIR\", with the impulse responses of the two ears for each direction.");
}

// A file of the convention with a third receiver is no head, and the sentence says how many receivers it holds.
TEST_F(AudioSofaEngineTest, RefusesAnotherCountOfReceivers) {
    harness.start();
    EXPECT_EQ(fail(readFile("three-receivers.sofa")), "The file \"heads/listener.sofa\" holds 3 receivers, and a set of the responses of a head holds two, the left ear and then the right one.");
}

// A file that changed to a damaged one keeps the set that the asset had.
TEST_F(AudioSofaEngineTest, KeepsItsSetWhenAReloadFails) {
    harness.start();
    const haylen::assets::AssetClient asset = load(readFile("head.sofa"));

    content = readFile("damaged.sofa");
    EXPECT_THROW(asset.reload(reader.getClient(), {.path = "heads/listener.sofa"}), haylen::core::ContractError);
    EXPECT_EQ(accessors.read(asset.getValue(), 2).getInteger(), 4);
    asset.release();
}

} // namespace audio_sofa_plugin
