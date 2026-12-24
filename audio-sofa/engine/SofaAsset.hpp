#pragma once

#include <cstdint>
#include <utility>

#include "HrtfSet.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"

namespace audio_sofa_plugin {

class AudioSofaEngine;

// An asset of the type `audio-sofa.hrtfSet`, which the asset manager of the engine holds, whose value is the object of the type `audio-sofa.HrtfSet` that scripts read and hand to the mixer.
class SofaAsset final {
  public:
    SofaAsset(const AudioSofaEngine& owner, HrtfSet value) noexcept : engine(owner), set(std::move(value)) {}

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

  private:
    static const HaylenAssetsAssetTable kTable;

    static HaylenResult listDependencies(void* self, HaylenSink dependencies, HaylenError* error);
    static HaylenResult finalize(void* self, HaylenError* error);
    static HaylenResult reload(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error);
    static HaylenInstance getValue(void* self);
    static void release(void* self);

    const AudioSofaEngine& engine;
    HrtfSet set;
};

} // namespace audio_sofa_plugin
