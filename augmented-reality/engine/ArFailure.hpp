#pragma once

#include <stdexcept>
#include <string>

#include <haylen/contract/HaylenContract.h>

namespace augmented_reality_plugin {

// A call of the app or of the system that failed, with the code that tells the engine why and a sentence for the person who builds the app.
class ArFailure final : public std::runtime_error {
  public:
    ArFailure(HaylenResult result, const std::string& message) : std::runtime_error(message), code(result) {}

    [[nodiscard]] HaylenResult getCode() const noexcept {
        return code;
    }

  private:
    HaylenResult code;
};

} // namespace augmented_reality_plugin
