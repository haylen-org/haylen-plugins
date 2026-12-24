#include "AudioSofaEngine.hpp"

#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "PackageFile.hpp"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenPlatform.h"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_audio_sofa(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return audio_sofa_plugin::AudioSofaEngine::define(definition);
}

namespace audio_sofa_plugin {

const HaylenCoreTypeAccessorsTable AudioSofaEngine::kAccessors{&AudioSofaEngine::read, &AudioSofaEngine::write, &AudioSofaEngine::invoke, &AudioSofaEngine::isValid};

HaylenResult AudioSofaEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<AudioSofaEngine>();
    const std::array<std::pair<const char*, HaylenObject*>, 5> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &part->lifetimes},
        {HAYLEN_CORE_TYPES_SERVICE, &part->types},
        {HAYLEN_ASSETS_TYPES_SERVICE, &part->assetTypes},
        {HAYLEN_PLATFORM_DATA_VIEWS_SERVICE, &part->dataViews},
        {HAYLEN_AUDIO_MIXER_SERVICE, &part->mixer},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        part->requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Audio SOFA");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->start = &AudioSofaEngine::start;
    definition->stop = &AudioSofaEngine::stop;
    definition->release = &AudioSofaEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString AudioSofaEngine::text(std::string_view value) noexcept {
    return {value.data(), value.size()};
}

HaylenResult AudioSofaEngine::fail(HaylenError* error, HaylenResult code, std::string_view message) noexcept {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return code;
}

HrtfSet AudioSofaEngine::readSet(HaylenObject file, std::string_view path) const {
    const std::vector<char> bytes = PackageFile::read(file, dataViews, path);
    return HrtfSet::read(path, bytes, sampleRate);
}

// The rate of the mixer stays for the life of the engine, so the sets of every load take it from the start.
HaylenResult AudioSofaEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    auto* part = static_cast<AudioSofaEngine*>(self);
    HaylenAudioMixerFormat format{};
    format.header.type = HAYLEN_AUDIO_MIXER_FORMAT_TYPE;
    static_cast<const HaylenAudioMixerTable*>(part->mixer.table)->getFormat(part->mixer.self, &format);
    part->sampleRate = format.sampleRate;

    const HaylenResult registered = part->addSetType(error);
    if (registered != HAYLEN_RESULT_OK) {
        return registered;
    }

    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->create(part->lifetimes.self, &options, &part->owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    part->type.emplace(*part);
    HaylenHandle added = 0;
    return static_cast<const HaylenAssetsTypesTable*>(part->assetTypes.table)->add(part->assetTypes.self, part->type->getObject(), part->owner, &added, error);
}

// Ends the owner of the asset type, which removes it, and the assets of the type leave the cache with it.
void AudioSofaEngine::stop(void* self) {
    auto* part = static_cast<AudioSofaEngine*>(self);
    if (part->owner != 0) {
        static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->end(part->lifetimes.self, std::exchange(part->owner, 0));
    }

    part->type.reset();
}

// The engine stops only a part that started, so the owner that a failed start left ends here.
void AudioSofaEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<AudioSofaEngine> part(static_cast<AudioSofaEngine*>(self));
}

// The type of the values lives in the type registry of the engine, so every engine registers it again.
HaylenResult AudioSofaEngine::addSetType(HaylenError* error) {
    const std::array<std::string_view, 3> names{"sampleRate", "length", "directionCount"};
    const std::array<std::string_view, 3> units{"hertz", "samples", ""};
    std::array<HaylenCoreTypesProperty, 3> properties{};
    for (std::size_t index = 0; index < properties.size(); ++index) {
        HaylenCoreTypesProperty& property = properties[index];
        property.header.type = HAYLEN_CORE_TYPES_PROPERTY_TYPE;
        property.name = text(names[index]);
        property.kind = HAYLEN_CORE_TYPES_KIND_INTEGER;
        property.access = HAYLEN_CORE_TYPES_ACCESS_READ_ONLY;
        property.unit = text(units[index]);
        property.range.header.type = HAYLEN_CORE_TYPES_RANGE_TYPE;
    }

    HaylenCoreTypesMethod use{};
    use.header.type = HAYLEN_CORE_TYPES_METHOD_TYPE;
    use.name = text("use");
    HaylenCoreTypesDefinition definition{};
    definition.header.type = HAYLEN_CORE_TYPES_DEFINITION_TYPE;
    definition.name = text(kValueType);
    definition.category = HAYLEN_CORE_TYPES_CATEGORY_OBJECT;
    definition.properties = properties.data();
    definition.propertiesCount = properties.size();
    definition.methods = &use;
    definition.methodsCount = 1;
    const HaylenObject accessors{&kAccessors, this};
    return static_cast<const HaylenCoreTypesTable*>(types.table)->add(types.self, &definition, accessors, &setType, error);
}

// The properties come in the order of the definition: the sample rate, the length of a response and the count of directions.
HaylenResult AudioSofaEngine::read(void* self, HaylenInstance target, std::uint32_t property, HaylenVariant* result, HaylenError* error) {
    static_cast<void>(self);
    static_cast<void>(error);
    const auto& set = *static_cast<const HrtfSet*>(target.pointer);
    const std::array<std::uint32_t, 3> values{set.getSampleRate(), set.getLength(), set.getDirectionCount()};
    *result = {};
    result->kind = HAYLEN_VARIANT_INTEGER;
    result->value.integer = values.at(property);
    return HAYLEN_RESULT_OK;
}

// Every property of the type is read-only, so the engine never writes one.
HaylenResult AudioSofaEngine::write(void* self, HaylenInstance target, std::uint32_t property, HaylenVariant value, HaylenError* error) {
    static_cast<void>(self);
    static_cast<void>(target);
    static_cast<void>(property);
    static_cast<void>(value);
    return fail(error, HAYLEN_RESULT_UNSUPPORTED, "The properties of a set of head responses are read-only.");
}

// The one method, `use`, gives the binaural voices that start from then on the responses of the set.
HaylenResult AudioSofaEngine::invoke(void* self, HaylenInstance target, std::uint32_t method, const HaylenVariant* arguments, std::size_t argumentsCount, HaylenVariant* result, HaylenError* error) {
    static_cast<void>(method);
    static_cast<void>(arguments);
    static_cast<void>(argumentsCount);
    const auto* part = static_cast<const AudioSofaEngine*>(self);
    const std::span<const std::byte> file = static_cast<const HrtfSet*>(target.pointer)->getFile();
    *result = {};
    return static_cast<const HaylenAudioMixerTable*>(part->mixer.table)->setHrtfSet(part->mixer.self, {file.data(), file.size()}, error);
}

// A set lives as long as the asset that holds it, which the engine keeps while a script holds its value.
bool AudioSofaEngine::isValid(void* self, HaylenInstance target) {
    static_cast<void>(self);
    static_cast<void>(target);
    return true;
}

} // namespace audio_sofa_plugin
