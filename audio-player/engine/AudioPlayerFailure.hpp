#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace audio_player_plugin {

// A call that the engine part refuses, which answers the promise of the Lua API with its sentence and its code, such as `unsupported`.
class AudioPlayerFailure final : public std::runtime_error {
  public:
    AudioPlayerFailure(const std::string& message, std::string value) : std::runtime_error(message), code(std::move(value)) {}

    [[nodiscard]] const std::string& getCode() const noexcept {
        return code;
    }

  private:
    std::string code;
};

} // namespace audio_player_plugin
