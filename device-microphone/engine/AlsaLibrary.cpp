#include "AlsaLibrary.hpp"

#include <dlfcn.h>

namespace device_microphone_plugin {

// The library stays loaded until the process ends, since the plugins that ALSA opens for a sound server may keep threads of their own.
std::shared_ptr<const AlsaLibrary> AlsaLibrary::load() {
    void* library = dlopen(kName, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
    if (library == nullptr) {
        return nullptr;
    }

    auto loading = std::make_shared<AlsaLibrary>();
    bool complete = true;
    complete = find(library, loading->open, "snd_pcm_open") && complete;
    complete = find(library, loading->close, "snd_pcm_close") && complete;
    complete = find(library, loading->configure, "snd_pcm_set_params") && complete;
    complete = find(library, loading->start, "snd_pcm_start") && complete;
    complete = find(library, loading->wait, "snd_pcm_wait") && complete;
    complete = find(library, loading->read, "snd_pcm_readi") && complete;
    complete = find(library, loading->recover, "snd_pcm_recover") && complete;
    complete = find(library, loading->describe, "snd_strerror") && complete;
    dlclose(library);
    return complete ? loading : nullptr;
}

template <typename Function> bool AlsaLibrary::find(void* library, Function& function, const char* name) {
    function = reinterpret_cast<Function>(dlsym(library, name));
    return function != nullptr;
}

} // namespace device_microphone_plugin
