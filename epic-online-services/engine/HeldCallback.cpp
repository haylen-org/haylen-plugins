#include "HeldCallback.hpp"

#include <utility>

namespace epic_online_services {

HeldCallback::HeldCallback(HeldCallback&& other) noexcept : callback(std::exchange(other.callback, {})) {}

HeldCallback& HeldCallback::operator=(HeldCallback&& other) noexcept {
    if (this != &other) {
        reset();
        callback = std::exchange(other.callback, {});
    }

    return *this;
}

HeldCallback::~HeldCallback() {
    reset();
}

void HeldCallback::invoke(const HaylenStruct& arguments) const {
    if (callback.invoke != nullptr) {
        callback.invoke(callback.user, &arguments);
    }
}

void HeldCallback::reset() noexcept {
    const HaylenCallback released = std::exchange(callback, {});
    if (released.release != nullptr) {
        released.release(released.user);
    }
}

} // namespace epic_online_services
