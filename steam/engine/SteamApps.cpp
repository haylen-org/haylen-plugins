#include "SteamApps.hpp"

#include <array>
#include <string>

namespace steam_plugin {

void SteamApps::run(std::string_view method, const Json& params, const SteamReply& reply) {
    if (method == "status") {
        reply.resolve(getStatus());
        return;
    }
    if (method == "setFloatingKeyboard") {
        keyboard.setEnabled(params.value("enabled", true));
        reply.resolve(true);
        return;
    }

    const SteamClient::Interfaces& steam = client.getInterfaces();
    const AppId_t app = params.value("appId", AppId_t{0});
    if (method == "ownsApp") {
        reply.resolve(steam.apps->BIsSubscribedApp(app));
    } else if (method == "dlc") {
        reply.resolve(getDlc());
    } else if (method == "installDlc") {
        steam.apps->InstallDLC(app);
        reply.resolve(true);
    } else if (method == "uninstallDlc") {
        steam.apps->UninstallDLC(app);
        reply.resolve(true);
    } else if (method == "setNotificationPosition") {
        steam.utils->SetOverlayNotificationPosition(readPosition(params.value("position", std::string("bottomRight"))));
        reply.resolve(true);
    }
}

SteamApps::Json SteamApps::getStatus() const {
    if (!client.isRunning()) {
        return {{"available", false}, {"reason", client.getReason()}};
    }

    const SteamClient::Interfaces& steam = client.getInterfaces();
    const CSteamID user = steam.user->GetSteamID();
    Json status = Json::object();
    status["available"] = true;
    status["appId"] = steam.utils->GetAppID();
    status["user"] = {{"id", std::to_string(user.ConvertToUint64())}, {"name", steam.friends->GetPersonaName()}, {"loggedOn", steam.user->BLoggedOn()}};
    status["language"] = steam.apps->GetCurrentGameLanguage();
    status["country"] = steam.utils->GetIPCountry();
    status["buildId"] = steam.apps->GetAppBuildId();
    status["hardware"] = getName(kHardware, static_cast<std::size_t>(steam.utils->IsRunningOnSteamHardware()));
    status["defaultSettings"] = getName(kDefaultSettings, static_cast<std::size_t>(steam.utils->GetSteamHardwareDefaultConfig()));
    status["proton"] = steam.utils->IsRunningUnderProton();
    status["bigPicture"] = steam.utils->IsSteamInBigPictureMode();
    status["overlayEnabled"] = steam.utils->IsOverlayEnabled();
    status["cloudEnabled"] = steam.storage->IsCloudEnabledForAccount() && steam.storage->IsCloudEnabledForApp();
    return status;
}

SteamApps::Json SteamApps::getDlc() const {
    const SteamClient::Interfaces& steam = client.getInterfaces();
    Json list = Json::array();
    const int count = steam.apps->GetDLCCount();
    for (int index = 0; index < count; ++index) {
        AppId_t app = 0;
        bool available = false;
        std::array<char, 256> name{};
        if (!steam.apps->BGetDLCDataByIndex(index, &app, &available, name.data(), static_cast<int>(name.size()))) {
            continue;
        }

        list.push_back({{"appId", app}, {"name", name.data()}, {"available", available}, {"owned", steam.apps->BIsSubscribedApp(app)}, {"installed", steam.apps->BIsDlcInstalled(app)}});
    }

    return list;
}

ENotificationPosition SteamApps::readPosition(std::string_view name) {
    if (name == "topLeft") {
        return k_EPositionTopLeft;
    }
    if (name == "topRight") {
        return k_EPositionTopRight;
    }
    if (name == "bottomLeft") {
        return k_EPositionBottomLeft;
    }

    return k_EPositionBottomRight;
}

} // namespace steam_plugin
