#include "EosAccount.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

#include "Contract.hpp"

namespace epic_online_services_plugin {

const HaylenNetAuthenticatorTable EosAccount::kTable{&EosAccount::signIn, &EosAccount::signOut};

EosAccount::EosAccount(EosClient& value, EpicOnlineServicesBridge events) : client(value), bridge(events), group(value.createGroup()) {
    if (client.isRunning()) {
        listen();
    }
}

// The SDK removes a notification at once, so no callback reaches the account after this.
EosAccount::~EosAccount() {
    client.forget(group);
    if (!client.isRunning()) {
        return;
    }

    client.getApi().connectRemoveNotifyAuthExpiration(client.getInterfaces().connect, expirations);
    client.getApi().connectRemoveNotifyLoginStatusChanged(client.getInterfaces().connect, statuses);
}

std::optional<EosAccount::Request> EosAccount::read(HaylenVariant options, std::string& failure) {
    Request read;
    std::string method = "accountPortal";
    if (options.kind == HAYLEN_VARIANT_MAP) {
        const HaylenVariantMap& map = options.value.map;
        for (std::size_t index = 0; index < map.count; ++index) {
            if (map.values[index].kind != HAYLEN_VARIANT_STRING) {
                continue;
            }

            const std::string_view key = Contract::view(map.keys[index]);
            const std::string value(Contract::view(map.values[index].value.string));
            if (key == "method") {
                method = value;
            } else if (key == "token") {
                read.token = value;
            } else if (key == "host") {
                read.host = value;
            } else if (key == "credential") {
                read.credential = value;
            } else if (key == "type") {
                read.type = value;
            } else if (key == "displayName") {
                read.displayName = value;
            }
        }
    }

    constexpr std::array<std::pair<std::string_view, Method>, 6> kMethods{{
        {"accountPortal", Method::AccountPortal},
        {"persistent", Method::Persistent},
        {"exchangeCode", Method::ExchangeCode},
        {"developer", Method::Developer},
        {"deviceId", Method::DeviceId},
        {"external", Method::External},
    }};
    const auto* found = std::ranges::find(kMethods, std::string_view(method), &std::pair<std::string_view, Method>::first);
    if (found == kMethods.end()) {
        failure = "The sign-in of Epic Online Services has no method \"" + method + "\". Use \"accountPortal\", \"persistent\", \"exchangeCode\", \"developer\", \"deviceId\" or \"external\".";
        return std::nullopt;
    }

    read.method = found->second;
    return read;
}

std::optional<EOS_EExternalCredentialType> EosAccount::readType(const std::string& type) {
    constexpr std::array<std::pair<std::string_view, EOS_EExternalCredentialType>, 6> kTypes{{
        {"steamSessionTicket", EOS_EExternalCredentialType::EOS_ECT_STEAM_SESSION_TICKET},
        {"appleIdToken", EOS_EExternalCredentialType::EOS_ECT_APPLE_ID_TOKEN},
        {"googleIdToken", EOS_EExternalCredentialType::EOS_ECT_GOOGLE_ID_TOKEN},
        {"openIdAccessToken", EOS_EExternalCredentialType::EOS_ECT_OPENID_ACCESS_TOKEN},
        {"discordAccessToken", EOS_EExternalCredentialType::EOS_ECT_DISCORD_ACCESS_TOKEN},
        {"itchioJwt", EOS_EExternalCredentialType::EOS_ECT_ITCHIO_JWT},
    }};
    const auto* found = std::ranges::find(kTypes, std::string_view(type), &std::pair<std::string_view, EOS_EExternalCredentialType>::first);
    if (found == kTypes.end()) {
        return std::nullopt;
    }

    return found->second;
}

void EosAccount::listen() {
    const EosApi& api = client.getApi();
    EOS_Connect_AddNotifyAuthExpirationOptions expirationOptions{};
    expirationOptions.ApiVersion = EOS_CONNECT_ADDNOTIFYAUTHEXPIRATION_API_LATEST;
    expirations = api.connectAddNotifyAuthExpiration(client.getInterfaces().connect, &expirationOptions, this, &EosAccount::onExpiring);
    EOS_Connect_AddNotifyLoginStatusChangedOptions statusOptions{};
    statusOptions.ApiVersion = EOS_CONNECT_ADDNOTIFYLOGINSTATUSCHANGED_API_LATEST;
    statuses = api.connectAddNotifyLoginStatusChanged(client.getInterfaces().connect, &statusOptions, this, &EosAccount::onStatus);
}

// An Epic account signs in first, and its ID token then signs in the product user of the same person.
void EosAccount::loginEpic(EOS_ELoginCredentialType type, const char* id, const char* token) {
    EOS_Auth_Credentials credentials{};
    credentials.ApiVersion = EOS_AUTH_CREDENTIALS_API_LATEST;
    credentials.Id = id;
    credentials.Token = token;
    credentials.Type = type;
    credentials.SystemAuthCredentialsOptions = client.getSystem().getAuthOptions();
    EOS_Auth_LoginOptions options{};
    options.ApiVersion = EOS_AUTH_LOGIN_API_LATEST;
    options.Credentials = &credentials;
    options.ScopeFlags = static_cast<EOS_EAuthScopeFlags>(static_cast<int>(EOS_EAuthScopeFlags::EOS_AS_BasicProfile) | static_cast<int>(EOS_EAuthScopeFlags::EOS_AS_FriendsList) | static_cast<int>(EOS_EAuthScopeFlags::EOS_AS_Presence));
    // clang-format off
    void* pending = client.await<EOS_Auth_LoginCallbackInfo>(group, [this](const void* data) {
        const auto& login = *static_cast<const EOS_Auth_LoginCallbackInfo*>(data);
        if (login.ResultCode != EOS_EResult::EOS_Success) {
            fail(login.ResultCode, "The Epic account did not sign in: " + client.describe(login.ResultCode) + ".");
            return;
        }

        epic = login.LocalUserId;
        EOS_Auth_CopyIdTokenOptions tokenOptions{};
        tokenOptions.ApiVersion = EOS_AUTH_COPYIDTOKEN_API_LATEST;
        tokenOptions.AccountId = epic;
        EOS_Auth_IdToken* idToken = nullptr;
        if (client.getApi().authCopyIdToken(client.getInterfaces().auth, &tokenOptions, &idToken) != EOS_EResult::EOS_Success || idToken == nullptr) {
            answer("failed", "Epic Online Services gave no ID token for the Epic account.");
            return;
        }

        const std::string jwt = idToken->JsonWebToken;
        client.getApi().authIdTokenRelease(idToken);
        connect(EOS_EExternalCredentialType::EOS_ECT_EPIC_ID_TOKEN, jwt, "");
    });
    // clang-format on
    client.getApi().authLogin(client.getInterfaces().auth, &options, pending, &EosClient::complete<EOS_Auth_LoginCallbackInfo>);
}

// The account of the device stays on the device, so creating it again finds the one that exists.
void EosAccount::createDevice() {
    EOS_Connect_CreateDeviceIdOptions options{};
    options.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST;
    options.DeviceModel = "Haylen";
    // clang-format off
    void* pending = client.await<EOS_Connect_CreateDeviceIdCallbackInfo>(group, [this](const void* data) {
        const auto& created = *static_cast<const EOS_Connect_CreateDeviceIdCallbackInfo*>(data);
        if (created.ResultCode != EOS_EResult::EOS_Success && created.ResultCode != EOS_EResult::EOS_DuplicateNotAllowed) {
            fail(created.ResultCode, "Epic Online Services did not make the account of the device: " + client.describe(created.ResultCode) + ".");
            return;
        }

        connect(EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN, "", request.displayName);
    });
    // clang-format on
    client.getApi().connectCreateDeviceId(client.getInterfaces().connect, &options, pending, &EosClient::complete<EOS_Connect_CreateDeviceIdCallbackInfo>);
}

// A person that signs in to the product for the first time gets a product user, which the continuance token of the failed login makes.
void EosAccount::connect(EOS_EExternalCredentialType type, const std::string& token, const std::string& displayName) {
    EOS_Connect_Credentials credentials{};
    credentials.ApiVersion = EOS_CONNECT_CREDENTIALS_API_LATEST;
    credentials.Token = token.empty() ? nullptr : token.c_str();
    credentials.Type = type;
    EOS_Connect_UserLoginInfo info{};
    info.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST;
    info.DisplayName = displayName.c_str();
    EOS_Connect_LoginOptions options{};
    options.ApiVersion = EOS_CONNECT_LOGIN_API_LATEST;
    options.Credentials = &credentials;
    options.UserLoginInfo = displayName.empty() ? nullptr : &info;
    // clang-format off
    void* pending = client.await<EOS_Connect_LoginCallbackInfo>(group, [this, displayName](const void* data) {
        const auto& login = *static_cast<const EOS_Connect_LoginCallbackInfo*>(data);
        if (login.ResultCode == EOS_EResult::EOS_Success) {
            finish(login.LocalUserId, displayName);
            return;
        }
        if (login.ResultCode != EOS_EResult::EOS_InvalidUser || login.ContinuanceToken == nullptr) {
            fail(login.ResultCode, "The user did not sign in to the services of the game: " + client.describe(login.ResultCode) + ".");
            return;
        }

        EOS_Connect_CreateUserOptions createOptions{};
        createOptions.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST;
        createOptions.ContinuanceToken = login.ContinuanceToken;
        void* creating = client.await<EOS_Connect_CreateUserCallbackInfo>(group, [this, displayName](const void* result) {
            const auto& created = *static_cast<const EOS_Connect_CreateUserCallbackInfo*>(result);
            if (created.ResultCode != EOS_EResult::EOS_Success) {
                fail(created.ResultCode, "Epic Online Services did not make the product user: " + client.describe(created.ResultCode) + ".");
                return;
            }

            finish(created.LocalUserId, displayName);
        });
        client.getApi().connectCreateUser(client.getInterfaces().connect, &createOptions, creating, &EosClient::complete<EOS_Connect_CreateUserCallbackInfo>);
    });
    // clang-format on
    client.getApi().connectLogin(client.getInterfaces().connect, &options, pending, &EosClient::complete<EOS_Connect_LoginCallbackInfo>);
}

// The name of an Epic account comes from its profile, and every other sign-in shows the name that the app gave.
void EosAccount::finish(EOS_ProductUserId product, const std::string& displayName) {
    if (epic == nullptr) {
        client.setUser({nullptr, product, client.toText(product), displayName});
        answer("", "");
        return;
    }

    name(product);
}

void EosAccount::name(EOS_ProductUserId product) {
    EOS_UserInfo_QueryUserInfoOptions options{};
    options.ApiVersion = EOS_USERINFO_QUERYUSERINFO_API_LATEST;
    options.LocalUserId = epic;
    options.TargetUserId = epic;
    // clang-format off
    void* pending = client.await<EOS_UserInfo_QueryUserInfoCallbackInfo>(group, [this, product](const void*) {
        std::string displayName;
        EOS_UserInfo_CopyUserInfoOptions copyOptions{};
        copyOptions.ApiVersion = EOS_USERINFO_COPYUSERINFO_API_LATEST;
        copyOptions.LocalUserId = epic;
        copyOptions.TargetUserId = epic;
        EOS_UserInfo* info = nullptr;
        if (client.getApi().userInfoCopyUserInfo(client.getInterfaces().userInfo, &copyOptions, &info) == EOS_EResult::EOS_Success && info != nullptr) {
            displayName = info->DisplayName != nullptr ? info->DisplayName : "";
            client.getApi().userInfoRelease(info);
        }

        client.setUser({epic, product, client.toText(product), displayName});
        answer("", "");
    });
    // clang-format on
    client.getApi().userInfoQueryUserInfo(client.getInterfaces().userInfo, &options, pending, &EosClient::complete<EOS_UserInfo_QueryUserInfoCallbackInfo>);
}

// The person that closes the page of Epic turned the sign-in down, which needs no sentence.
void EosAccount::fail(EOS_EResult result, const std::string& message) {
    const std::string_view code = getCode(result);
    answer(code, code == "cancelled" ? "" : message);
}

// What an app does about a sign-in that failed follows the code of the engine.
std::string_view EosAccount::getCode(EOS_EResult result) {
    switch (result) {
    case EOS_EResult::EOS_Canceled:
        return "cancelled";
    case EOS_EResult::EOS_NoConnection:
    case EOS_EResult::EOS_TimedOut:
    case EOS_EResult::EOS_ServiceFailure:
    case EOS_EResult::EOS_Connect_ExternalServiceUnavailable:
        return "offline";
    case EOS_EResult::EOS_AccessDenied:
    case EOS_EResult::EOS_Auth_AccountLocked:
    case EOS_EResult::EOS_Auth_AccountNotActive:
    case EOS_EResult::EOS_Auth_AccountFeatureRestricted:
    case EOS_EResult::EOS_Auth_ParentalControls:
    case EOS_EResult::EOS_Auth_ExternalAuthRestricted:
        return "refused";
    case EOS_EResult::EOS_InvalidAuth:
    case EOS_EResult::EOS_Auth_Expired:
    case EOS_EResult::EOS_Auth_InvalidRefreshToken:
    case EOS_EResult::EOS_Auth_ExternalAuthExpired:
    case EOS_EResult::EOS_Connect_AuthExpired:
        return "sessionExpired";
    default:
        return "failed";
    }
}

// A sign-in that succeeds hands over the ID token of the product user as the ticket.
void EosAccount::answer(std::string_view code, const std::string& message) {
    const std::shared_ptr<haylen::core::ContractCallback> done = std::exchange(waiting, nullptr);
    if (done == nullptr) {
        return;
    }

    std::string ticket;
    const EosClient::User& user = client.getUser();
    const bool signedIn = code.empty();
    if (signedIn) {
        EOS_Connect_CopyIdTokenOptions options{};
        options.ApiVersion = EOS_CONNECT_COPYIDTOKEN_API_LATEST;
        options.LocalUserId = user.product;
        EOS_Connect_IdToken* token = nullptr;
        if (client.getApi().connectCopyIdToken(client.getInterfaces().connect, &options, &token) == EOS_EResult::EOS_Success && token != nullptr) {
            ticket = token->JsonWebToken;
            client.getApi().connectIdTokenRelease(token);
        }
    }

    HaylenNetAuthenticatorSignIn result{};
    result.header.type = HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE;
    result.account = Contract::text(signedIn ? user.id : std::string_view());
    result.name = Contract::text(signedIn ? user.name : std::string_view());
    result.ticket = {ticket.data(), ticket.size()};
    result.code = Contract::text(code);
    result.message = Contract::text(message);
    client.protect("The listener of a sign-in", [&]() { done->invoke(result.header); });
}

// The product user of an Epic account or of the device signs in again on its own before its login runs out, and the app signs in again with a fresh token of another platform once it hears the event `signInExpiring`.
void EOS_CALL EosAccount::onExpiring(const EOS_Connect_AuthExpirationCallbackInfo* info) {
    auto* account = static_cast<EosAccount*>(info->ClientData);
    // clang-format off
    account->client.protect("The renewal of a sign-in", [&]() {
        if (info->LocalUserId != account->client.getUser().product) {
            return;
        }

        const Method method = account->request.method;
        if (method == Method::External || method == Method::Developer || method == Method::ExchangeCode) {
            account->bridge.emit("epic-online-services.signInExpiring", "{}");
            return;
        }
        if (method == Method::DeviceId) {
            account->connect(EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN, "", account->request.displayName);
            return;
        }

        EOS_Auth_CopyIdTokenOptions tokenOptions{};
        tokenOptions.ApiVersion = EOS_AUTH_COPYIDTOKEN_API_LATEST;
        tokenOptions.AccountId = account->epic;
        EOS_Auth_IdToken* idToken = nullptr;
        if (account->client.getApi().authCopyIdToken(account->client.getInterfaces().auth, &tokenOptions, &idToken) == EOS_EResult::EOS_Success && idToken != nullptr) {
            const std::string jwt = idToken->JsonWebToken;
            account->client.getApi().authIdTokenRelease(idToken);
            account->connect(EOS_EExternalCredentialType::EOS_ECT_EPIC_ID_TOKEN, jwt, "");
        }
    });
    // clang-format on
}

void EOS_CALL EosAccount::onStatus(const EOS_Connect_LoginStatusChangedCallbackInfo* info) {
    auto* account = static_cast<EosAccount*>(info->ClientData);
    // clang-format off
    account->client.protect("The change of a sign-in", [&]() {
        if (info->LocalUserId != account->client.getUser().product || info->CurrentStatus != EOS_ELoginStatus::EOS_LS_NotLoggedIn) {
            return;
        }

        account->client.setUser({});
        account->epic = nullptr;
        account->bridge.emit("epic-online-services.signedOut", "{}");
    });
    // clang-format on
}

HaylenResult EosAccount::signIn(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error) {
    auto* account = static_cast<EosAccount*>(self);
    auto held = std::make_shared<haylen::core::ContractCallback>(done);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!account->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, account->client.getReason());
        }
        if (account->waiting != nullptr) {
            return Contract::fail(error, HAYLEN_RESULT_DENIED, "A sign-in of Epic Online Services is already running. Wait for it to end first.");
        }

        std::string failure;
        std::optional<Request> read = EosAccount::read(options, failure);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, failure);
        }

        const Request& wanted = *read;
        if ((wanted.method == Method::ExchangeCode || wanted.method == Method::External) && wanted.token.empty()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "This sign-in of Epic Online Services takes the option \"token\".");
        }
        if (wanted.method == Method::Developer && (wanted.host.empty() || wanted.credential.empty())) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The sign-in through the Developer Authentication Tool takes the options \"host\", such as \"localhost:6547\", and \"credential\".");
        }
        if ((wanted.method == Method::DeviceId || wanted.method == Method::External) && wanted.displayName.empty()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "This sign-in of Epic Online Services takes the option \"displayName\", the name that the services show for the user.");
        }

        std::optional<EOS_EExternalCredentialType> type;
        if (wanted.method == Method::External) {
            type = readType(wanted.type);
            if (!type) {
                return Contract::fail(error, HAYLEN_RESULT_INVALID, "The sign-in of Epic Online Services has no token type \"" + wanted.type + "\". Use \"steamSessionTicket\", \"appleIdToken\", \"googleIdToken\", \"openIdAccessToken\", \"discordAccessToken\" or \"itchioJwt\".");
            }
        }

        account->request = std::move(*read);
        account->waiting = held;
        account->epic = nullptr;
        const Request& current = account->request;
        switch (current.method) {
        case Method::AccountPortal:
            account->loginEpic(EOS_ELoginCredentialType::EOS_LCT_AccountPortal, nullptr, nullptr);
            break;
        case Method::Persistent:
            account->loginEpic(EOS_ELoginCredentialType::EOS_LCT_PersistentAuth, nullptr, nullptr);
            break;
        case Method::ExchangeCode:
            account->loginEpic(EOS_ELoginCredentialType::EOS_LCT_ExchangeCode, nullptr, current.token.c_str());
            break;
        case Method::Developer:
            account->loginEpic(EOS_ELoginCredentialType::EOS_LCT_Developer, current.host.c_str(), current.credential.c_str());
            break;
        case Method::DeviceId:
            account->createDevice();
            break;
        case Method::External:
            account->connect(*type, current.token, current.displayName);
            break;
        }
        return HAYLEN_RESULT_OK;
    });
}

// Signing out ends the login of the product user and of the Epic account, and a sign-in that still runs ends as cancelled.
HaylenResult EosAccount::signOut(void* self, HaylenError*) {
    auto* account = static_cast<EosAccount*>(self);
    account->client.forget(account->group);
    account->answer("cancelled", "");
    if (!account->client.isRunning()) {
        return HAYLEN_RESULT_OK;
    }

    const EosClient::User user = account->client.getUser();
    if (user.product != nullptr) {
        EOS_Connect_LogoutOptions options{};
        options.ApiVersion = EOS_CONNECT_LOGOUT_API_LATEST;
        options.LocalUserId = user.product;
        void* pending = account->client.await<EOS_Connect_LogoutCallbackInfo>(0, nullptr);
        account->client.getApi().connectLogout(account->client.getInterfaces().connect, &options, pending, &EosClient::complete<EOS_Connect_LogoutCallbackInfo>);
    }
    if (user.epic != nullptr) {
        EOS_Auth_LogoutOptions options{};
        options.ApiVersion = EOS_AUTH_LOGOUT_API_LATEST;
        options.LocalUserId = user.epic;
        void* pending = account->client.await<EOS_Auth_LogoutCallbackInfo>(0, nullptr);
        account->client.getApi().authLogout(account->client.getInterfaces().auth, &options, pending, &EosClient::complete<EOS_Auth_LogoutCallbackInfo>);
    }

    account->client.setUser({});
    account->epic = nullptr;
    return HAYLEN_RESULT_OK;
}

} // namespace epic_online_services_plugin
