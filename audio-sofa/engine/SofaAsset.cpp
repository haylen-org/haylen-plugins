#include "SofaAsset.hpp"

#include <string_view>

#include "AudioSofaEngine.hpp"

namespace audio_sofa_plugin {

const HaylenAssetsAssetTable SofaAsset::kTable{&SofaAsset::listDependencies, &SofaAsset::finalize, &SofaAsset::reload, &SofaAsset::getValue, &SofaAsset::release};

HaylenResult SofaAsset::listDependencies(void* self, HaylenSink dependencies, HaylenError* error) {
    static_cast<void>(self);
    static_cast<void>(dependencies);
    static_cast<void>(error);
    return HAYLEN_RESULT_OK;
}

HaylenResult SofaAsset::finalize(void* self, HaylenError* error) {
    static_cast<void>(self);
    static_cast<void>(error);
    return HAYLEN_RESULT_OK;
}

// A file that changed in development reads again in place, so every script that holds the asset sees the new set, and a file that no longer reads keeps the set it had.
HaylenResult SofaAsset::reload(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenError* error) {
    auto* asset = static_cast<SofaAsset*>(self);
    const std::string_view path(request->path.data, request->path.size);
    return asset->engine.guard(error, [&] { asset->set = asset->engine.readSet(file, path); });
}

HaylenInstance SofaAsset::getValue(void* self) {
    auto* asset = static_cast<SofaAsset*>(self);
    return {.type = asset->engine.getSetType(), .pointer = &asset->set};
}

void SofaAsset::release(void* self) {
    delete static_cast<SofaAsset*>(self);
}

} // namespace audio_sofa_plugin
