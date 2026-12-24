#include "SteamInput.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenInputActionSourceTable SteamInput::Binding::kTable{&SteamInput::Binding::read};

SteamInput::~SteamInput() {
    while (!bindings.empty()) {
        unbind(bindings.begin()->first);
    }
}

void SteamInput::run(std::string_view method, const Json& params, const SteamReply& reply) {
    ISteamInput* input = client.getInterfaces().input;
    if (method == "bindAction") {
        bind(params, reply);
    } else if (method == "unbindAction") {
        unbind(params.value("action", std::string()));
        reply.resolve(true);
    } else if (method == "activateActionSet") {
        const InputActionSetHandle_t set = input->GetActionSetHandle(params.value("set", std::string()).c_str());
        if (set == 0) {
            reply.reject("notFound", "The action manifest of the app has no action set \"" + params.value("set", std::string()) + "\".");
            return;
        }
        input->ActivateActionSet(STEAM_INPUT_HANDLE_ALL_CONTROLLERS, set);
        reply.resolve(true);
    } else if (method == "showBindingPanel") {
        reply.resolve(controllerCount > 0 && input->ShowBindingPanel(controllers[0]));
    } else if (method == "actionOrigins") {
        reply.resolve(getOrigins(params));
    }
}

void SteamInput::update() {
    ISteamInput* input = client.getInterfaces().input;
    input->RunFrame();
    controllerCount = input->GetConnectedControllers(controllers.data());
}

void SteamInput::bind(const Json& params, const SteamReply& reply) {
    if (services.sources.table == nullptr) {
        reply.reject("unsupported", "The engine of the app reads no actions, so Steam Input has no action to serve.");
        return;
    }

    ISteamInput* input = client.getInterfaces().input;
    const std::string action = params.value("action", std::string());
    const std::string steamAction = params.value("steamAction", action);
    auto binding = std::make_unique<Binding>();
    binding->input = this;
    binding->analog = params.value("analog", false);
    binding->digital = binding->analog ? 0 : input->GetDigitalActionHandle(steamAction.c_str());
    binding->stick = binding->analog ? input->GetAnalogActionHandle(steamAction.c_str()) : 0;
    if (binding->digital == 0 && binding->stick == 0) {
        reply.reject("notFound", "The action manifest of the app has no " + std::string(binding->analog ? "analog" : "digital") + " action \"" + steamAction + "\".");
        return;
    }

    unbind(action);
    const std::array<HaylenString, 1> layouts{Contract::text("gamepad")};
    HaylenInputActionSourcesDescription description{};
    description.header.type = HAYLEN_INPUT_ACTION_SOURCES_DESCRIPTION_TYPE;
    description.action = Contract::text(action);
    description.layouts = layouts.data();
    description.layoutsCount = layouts.size();
    const auto* table = static_cast<const HaylenInputActionSourcesTable*>(services.sources.table);
    if (table->add(services.sources.self, &description, {&Binding::kTable, binding.get()}, services.owner, &binding->handle, nullptr) != HAYLEN_RESULT_OK) {
        reply.reject("invalid", "The action map took no source for the action \"" + action + "\".");
        return;
    }

    bindings.insert_or_assign(action, std::move(binding));
    reply.resolve(true);
}

void SteamInput::unbind(const std::string& action) {
    const auto found = bindings.find(action);
    if (found == bindings.end()) {
        return;
    }

    static_cast<const HaylenInputActionSourcesTable*>(services.sources.table)->remove(services.sources.self, found->second->handle, nullptr);
    bindings.erase(found);
}

// The names of the buttons and sticks that the user bound to an action, in the language of Steam, which the app shows in its prompts.
SteamInput::Json SteamInput::getOrigins(const Json& params) const {
    ISteamInput* input = client.getInterfaces().input;
    Json names = Json::array();
    if (controllerCount == 0) {
        return names;
    }

    const std::string steamAction = params.value("steamAction", std::string());
    const InputActionSetHandle_t set = input->GetActionSetHandle(params.value("set", std::string()).c_str());
    std::array<EInputActionOrigin, STEAM_INPUT_MAX_ORIGINS> origins{};
    const int count = params.value("analog", false) ? input->GetAnalogActionOrigins(controllers[0], set, input->GetAnalogActionHandle(steamAction.c_str()), origins.data()) : input->GetDigitalActionOrigins(controllers[0], set, input->GetDigitalActionHandle(steamAction.c_str()), origins.data());
    for (const EInputActionOrigin origin : std::span(origins.data(), static_cast<std::size_t>(std::max(count, 0)))) {
        names.push_back(input->GetStringForActionOrigin(origin));
    }

    return names;
}

// A button reads 1 while any controller holds it, and a stick reads the vector of the controller that pushes it furthest, with its length as the value.
HaylenResult SteamInput::Binding::read(void* self, HaylenInputActionSourceReading* result, HaylenError*) {
    const auto* binding = static_cast<const Binding*>(self);
    const SteamInput& owner = *binding->input;
    ISteamInput* input = owner.client.getInterfaces().input;
    result->value = 0;
    result->vector = {0, 0};
    for (const InputHandle_t controller : std::span(owner.controllers.data(), static_cast<std::size_t>(std::max(owner.controllerCount, 0)))) {
        if (!binding->analog) {
            const InputDigitalActionData_t data = input->GetDigitalActionData(controller, binding->digital);
            result->value = std::max(result->value, data.bActive && data.bState ? 1.0F : 0.0F);
            continue;
        }

        const InputAnalogActionData_t data = input->GetAnalogActionData(controller, binding->stick);
        const float length = std::hypot(data.x, data.y);
        if (data.bActive && length > result->value) {
            result->value = std::min(length, 1.0F);
            result->vector = {data.x, data.y};
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace steam_plugin
