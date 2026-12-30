#pragma once

#include <cstddef>
#include <cstdint>

#include "SteamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace steam_plugin {

// Wraps the text input of the platform, so a field that starts editing in the Big Picture mode of Steam, which is also how a Steam Deck plays games, opens the floating keyboard of Steam over the rest of the field, whose keys reach the text input of the platform as typed text. Everything else goes to the text input that it wraps, and an app turns the keyboard off with `steam.setFloatingKeyboardAsync(false)`.
class SteamKeyboard final {
  public:
    static const HaylenPlatformTextInputTable kTable;

    explicit SteamKeyboard(const SteamClient& value) : client(value) {}

    void setEnabled(bool value) {
        enabled = value;
    }

    // The text input that the wrapper forwards to, which the engine fills as it resolves the provision.
    HaylenObject wrapped{};

  private:
    [[nodiscard]] const HaylenPlatformTextInputTable& getWrapped() const {
        return *static_cast<const HaylenPlatformTextInputTable*>(wrapped.table);
    }

    [[nodiscard]] bool shows() const;
    [[nodiscard]] static EFloatingGamepadTextInputMode getMode(std::uint32_t kind);

    static bool isNative(void* self);
    static HaylenResult edit(void* self, const HaylenPlatformTextInputField* field, HaylenError* error);
    static void finish(void* self);
    static HaylenResult setVisibleFields(void* self, const HaylenPlatformTextInputField* fields, size_t fieldsCount, float tapSlop, HaylenError* error);
    static void submitForm(void* self, uint64_t form);
    static HaylenResult showEditMenu(void* self, uint64_t field, HaylenRect target, const uint32_t* commands, size_t commandsCount, HaylenError* error);
    static void hideEditMenu(void* self);

    const SteamClient& client;
    bool enabled = true;
    std::uint64_t editing = 0;
};

} // namespace steam_plugin
