#include "SofaType.hpp"

#include <string_view>

#include "AudioSofaEngine.hpp"
#include "SofaAsset.hpp"

namespace audio_sofa_plugin {

const HaylenAssetsTypeTable SofaType::kTable{&SofaType::describe, &SofaType::listExtensions, &SofaType::listOptions, &SofaType::decode};

void SofaType::describe(void* self, HaylenAssetsTypeDescription* result) {
    static_cast<void>(self);
    *result = {};
    result->header.type = HAYLEN_ASSETS_TYPE_DESCRIPTION_TYPE;
    result->name = AudioSofaEngine::text(AudioSofaEngine::kAssetType);
    result->reloads = true;
}

void SofaType::listExtensions(void* self, HaylenSink extensions) {
    static_cast<void>(self);
    HaylenAssetsTypeExtension extension{};
    extension.header.type = HAYLEN_ASSETS_TYPE_EXTENSION_TYPE;
    extension.text = AudioSofaEngine::text(".sofa");
    extensions.write(extensions.user, &extension);
}

// A set takes no options, since the rate of the mixer decides how it is resampled.
void SofaType::listOptions(void* self, HaylenSink options) {
    static_cast<void>(self);
    static_cast<void>(options);
}

// Runs on a thread of the task pool, where it reads the file whole and converts it, touching nothing of the engine but the services that any thread calls.
HaylenResult SofaType::decode(void* self, HaylenObject file, const HaylenAssetsAssetRequest* request, HaylenObject* result, HaylenError* error) {
    const AudioSofaEngine& engine = static_cast<SofaType*>(self)->engine;
    const std::string_view path(request->path.data, request->path.size);
    return engine.guard(error, [&] { *result = (new SofaAsset(engine, engine.readSet(file, path)))->getObject(); });
}

} // namespace audio_sofa_plugin
