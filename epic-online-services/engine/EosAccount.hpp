#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "EosClient.hpp"
#include "EpicOnlineServicesBridge.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace epic_online_services_plugin {

// The authenticator `epic-online-services.Account`, which signs the user in to the services of the game: with an Epic account through the account portal, a login that the SDK kept, an exchange code of the Epic Games launcher or the Developer Authentication Tool, with an account of the device that needs no login, or with the token of another platform, such as a Steam session ticket or an Apple ID token. It hands the server of the app the ID token of the product user, a signed JSON Web Token that the server checks with the public keys of Epic to know the account.
class EosAccount final {
  public:
    static const HaylenNetAuthenticatorTable kTable;

    EosAccount(EosClient& value, EpicOnlineServicesBridge events);
    EosAccount(const EosAccount&) = delete;
    EosAccount& operator=(const EosAccount&) = delete;
    ~EosAccount();

  private:
    // How the user signs in, from the option `method` of the sign-in.
    enum class Method { AccountPortal, Persistent, ExchangeCode, Developer, DeviceId, External };

    struct Request {
        Method method = Method::AccountPortal;
        std::string token;
        std::string host;
        std::string credential;
        std::string type;
        std::string displayName;
    };

    [[nodiscard]] static std::optional<Request> read(HaylenVariant options, std::string& failure);
    [[nodiscard]] static std::optional<EOS_EExternalCredentialType> readType(const std::string& type);

    void listen();
    void loginEpic(EOS_ELoginCredentialType type, const char* id, const char* token);
    void createDevice();
    void connect(EOS_EExternalCredentialType type, const std::string& token, const std::string& displayName);
    void name(EOS_ProductUserId product);
    void finish(EOS_ProductUserId product, const std::string& displayName);
    void answer(std::string_view code, const std::string& message);
    void fail(EOS_EResult result, const std::string& message);
    [[nodiscard]] static std::string_view getCode(EOS_EResult result);

    static void EOS_CALL onExpiring(const EOS_Connect_AuthExpirationCallbackInfo* info);
    static void EOS_CALL onStatus(const EOS_Connect_LoginStatusChangedCallbackInfo* info);

    static HaylenResult signIn(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error);
    static HaylenResult signOut(void* self, HaylenError* error);

    EosClient& client;
    EpicOnlineServicesBridge bridge;
    std::uint64_t group = 0;
    std::shared_ptr<haylen::core::ContractCallback> waiting;
    Request request;
    EOS_EpicAccountId epic = nullptr;
    EOS_NotificationId expirations = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId statuses = EOS_INVALID_NOTIFICATIONID;
};

} // namespace epic_online_services_plugin
