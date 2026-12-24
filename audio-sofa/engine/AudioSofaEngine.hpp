#pragma once

#include <array>
#include <cstdint>
#include <exception>
#include <new>
#include <optional>
#include <string_view>

#include "HrtfSet.hpp"
#include "SofaType.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_audio_sofa(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace audio_sofa_plugin {

// The engine part of the Audio SOFA plugin, which joins every engine of the app through the plugin contract. It registers the type `audio-sofa.HrtfSet` of the values of its assets and adds the asset type `audio-sofa.hrtfSet` under an owner of its own, which ends when the engine stops, and it hands a set to the mixer of the engine when a script asks.
class AudioSofaEngine final {
  public:
    static constexpr std::string_view kAssetType = "audio-sofa.hrtfSet";
    static constexpr std::string_view kValueType = "audio-sofa.HrtfSet";

    static HaylenResult define(HaylenPluginDefinition* definition);
    [[nodiscard]] static HaylenString text(std::string_view value) noexcept;

    // Reads the file of a package and converts the set it holds to the rate of the mixer, on any thread.
    [[nodiscard]] HrtfSet readSet(HaylenObject file, std::string_view path) const;

    [[nodiscard]] std::uint32_t getSetType() const noexcept {
        return setType;
    }

    // Runs the work of a call of the engine and answers its failure with its sentence, so no exception crosses into the engine.
    template <typename Work> HaylenResult guard(HaylenError* error, Work&& work) const noexcept {
        try {
            work();
            return HAYLEN_RESULT_OK;
        } catch (const std::bad_alloc&) {
            return fail(error, HAYLEN_RESULT_OUT_OF_MEMORY, "The set of head responses has no memory to load into.");
        } catch (const std::exception& failure) {
            return fail(error, HAYLEN_RESULT_FAILED, failure.what());
        }
    }

  private:
    static constexpr std::string_view kId = "audio-sofa";
    static const HaylenCoreTypeAccessorsTable kAccessors;

    static HaylenResult fail(HaylenError* error, HaylenResult code, std::string_view message) noexcept;
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult read(void* self, HaylenInstance target, std::uint32_t property, HaylenVariant* result, HaylenError* error);
    static HaylenResult write(void* self, HaylenInstance target, std::uint32_t property, HaylenVariant value, HaylenError* error);
    static HaylenResult invoke(void* self, HaylenInstance target, std::uint32_t method, const HaylenVariant* arguments, std::size_t argumentsCount, HaylenVariant* result, HaylenError* error);
    static bool isValid(void* self, HaylenInstance target);

    HaylenResult addSetType(HaylenError* error);

    HaylenObject lifetimes{};
    HaylenObject types{};
    HaylenObject assetTypes{};
    HaylenObject dataViews{};
    HaylenObject mixer{};
    std::array<HaylenServiceRequirement, 5> requirements{};
    std::optional<SofaType> type;
    HaylenOwner owner = 0;
    std::uint32_t setType = 0;
    std::uint32_t sampleRate = 0;
};

} // namespace audio_sofa_plugin
