#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"

namespace audio_sofa_plugin {

class AudioSofaEngine;

// The asset type `audio-sofa.hrtfSet` of the files `.sofa`, which the asset manager of the engine reads on the I/O pool and decodes on the task pool through `decode`.
class SofaType final {
  public:
    explicit SofaType(const AudioSofaEngine& owner) noexcept : engine(owner) {}

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

  private:
    static const HaylenAssetsTypeTable kTable;

    static void describe(void* self, HaylenAssetsTypeDescription* result);
    static void listExtensions(void* self, HaylenSink extensions);
    static void listOptions(void* self, HaylenSink options);
    static HaylenResult decode(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error);

    const AudioSofaEngine& engine;
};

} // namespace audio_sofa_plugin
