#include "SteamKeyboard.hpp"

#include <cmath>

namespace steam_plugin {

const HaylenPlatformTextInputTable SteamKeyboard::kTable{
    &SteamKeyboard::isNative, &SteamKeyboard::edit, &SteamKeyboard::finish, &SteamKeyboard::setVisibleFields, &SteamKeyboard::submitForm, &SteamKeyboard::showEditMenu, &SteamKeyboard::hideEditMenu,
};

bool SteamKeyboard::shows() const {
    if (!enabled || !client.isRunning()) {
        return false;
    }

    const SteamClient::Interfaces& steam = client.getInterfaces();
    return steam.utils->IsSteamRunningOnSteamDeck() || steam.utils->IsSteamInBigPictureMode();
}

EFloatingGamepadTextInputMode SteamKeyboard::getMode(std::uint32_t kind) {
    switch (kind) {
    case HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_MULTILINE:
        return k_EFloatingGamepadTextInputModeModeMultipleLines;
    case HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_EMAIL:
        return k_EFloatingGamepadTextInputModeModeEmail;
    case HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_NUMBER:
    case HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_DECIMAL:
    case HAYLEN_PLATFORM_TEXT_INPUT_KEYBOARD_PHONE:
        return k_EFloatingGamepadTextInputModeModeNumeric;
    default:
        return k_EFloatingGamepadTextInputModeModeSingleLine;
    }
}

bool SteamKeyboard::isNative(void* self) {
    const auto* keyboard = static_cast<const SteamKeyboard*>(self);
    return keyboard->getWrapped().isNative(keyboard->wrapped.self);
}

// The keyboard opens once for each field that starts editing, beside the rectangle of the field in the pixels of the window, and a field that moves or changes keeps it.
HaylenResult SteamKeyboard::edit(void* self, const HaylenPlatformTextInputField* field, HaylenError* error) {
    auto* keyboard = static_cast<SteamKeyboard*>(self);
    const HaylenResult edited = keyboard->getWrapped().edit(keyboard->wrapped.self, field, error);
    if (edited != HAYLEN_RESULT_OK || field->id == keyboard->editing) {
        return edited;
    }

    keyboard->editing = field->id;
    if (keyboard->shows()) {
        const HaylenRect bounds = field->bounds;
        keyboard->client.getInterfaces().utils->ShowFloatingGamepadTextInput(getMode(field->keyboard), static_cast<int>(std::lround(bounds.x)), static_cast<int>(std::lround(bounds.y)), static_cast<int>(std::lround(bounds.width)), static_cast<int>(std::lround(bounds.height)));
    }
    return HAYLEN_RESULT_OK;
}

void SteamKeyboard::finish(void* self) {
    auto* keyboard = static_cast<SteamKeyboard*>(self);
    if (keyboard->editing != 0 && keyboard->shows()) {
        keyboard->client.getInterfaces().utils->DismissFloatingGamepadTextInput();
    }

    keyboard->editing = 0;
    keyboard->getWrapped().finish(keyboard->wrapped.self);
}

HaylenResult SteamKeyboard::setVisibleFields(void* self, const HaylenPlatformTextInputField* fields, size_t fieldsCount, float tapSlop, HaylenError* error) {
    const auto* keyboard = static_cast<const SteamKeyboard*>(self);
    return keyboard->getWrapped().setVisibleFields(keyboard->wrapped.self, fields, fieldsCount, tapSlop, error);
}

void SteamKeyboard::submitForm(void* self, uint64_t form) {
    const auto* keyboard = static_cast<const SteamKeyboard*>(self);
    keyboard->getWrapped().submitForm(keyboard->wrapped.self, form);
}

HaylenResult SteamKeyboard::showEditMenu(void* self, uint64_t field, HaylenRect target, const uint32_t* commands, size_t commandsCount, HaylenError* error) {
    const auto* keyboard = static_cast<const SteamKeyboard*>(self);
    return keyboard->getWrapped().showEditMenu(keyboard->wrapped.self, field, target, commands, commandsCount, error);
}

void SteamKeyboard::hideEditMenu(void* self) {
    const auto* keyboard = static_cast<const SteamKeyboard*>(self);
    keyboard->getWrapped().hideEditMenu(keyboard->wrapped.self);
}

} // namespace steam_plugin
