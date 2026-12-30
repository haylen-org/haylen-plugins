#include "AlsaLibrary.hpp"

#include <haylen/native/posix/SystemLibrary.hpp>

namespace device_microphone_plugin {

AlsaLibrary::AlsaLibrary() {
    haylen::native::SystemLibrary library("libasound.so.2");
    library.find(open, "snd_pcm_open");
    library.find(close, "snd_pcm_close");
    library.find(configure, "snd_pcm_set_params");
    library.find(start, "snd_pcm_start");
    library.find(wait, "snd_pcm_wait");
    library.find(read, "snd_pcm_readi");
    library.find(recover, "snd_pcm_recover");
    library.find(describe, "snd_strerror");
    missing = library.getMissing();
}

} // namespace device_microphone_plugin
