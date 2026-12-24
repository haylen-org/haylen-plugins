#pragma once

#include <exception>
#include <new>
#include <string>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

#include "ArFailure.hpp"

namespace augmented_reality_plugin {

// The plain conversions and the answers of failures that every table of the engine part shares, so no exception of the plugin crosses into the engine.
class Contract final {
  public:
    [[nodiscard]] static HaylenString text(std::string_view value) noexcept {
        return {value.data(), value.size()};
    }

    [[nodiscard]] static std::string_view view(HaylenString value) noexcept {
        return {value.data, value.size};
    }

    static HaylenResult fail(HaylenError* error, HaylenResult result, std::string_view message) noexcept;

    // Runs a function of a table and answers what it throws as the failure of the call.
    template <typename Function> static HaylenResult guard(HaylenError* error, Function&& function) noexcept {
        try {
            return function();
        } catch (const ArFailure& failure) {
            return fail(error, failure.getCode(), failure.what());
        } catch (const std::bad_alloc&) {
            return fail(error, HAYLEN_RESULT_OUT_OF_MEMORY, "The plugin \"augmented-reality\" ran out of memory.");
        } catch (const std::exception& failure) {
            return fail(error, HAYLEN_RESULT_FAILED, failure.what());
        }
    }
};

} // namespace augmented_reality_plugin
