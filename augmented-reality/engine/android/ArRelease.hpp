#pragma once

#include <memory>

namespace augmented_reality_plugin {

// Ends an object of ARCore with the function of its C interface that lets go of it, so a `std::unique_ptr` owns the object.
template <auto Function> struct ArRelease final {
    template <typename Type> void operator()(Type* object) const noexcept {
        Function(object);
    }
};

} // namespace augmented_reality_plugin
