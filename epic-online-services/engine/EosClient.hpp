#pragma once

#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "EosApi.hpp"
#include "EosModule.hpp"
#include "EosSettings.hpp"
#include "EosSystem.hpp"

namespace epic_online_services_plugin {

// The client of Epic Online Services for the whole process: it loads the library of the SDK, starts the SDK and its platform once before the first engine, since the SDK starts only once in a process, and keeps the user that signed in, which outlives a restart of the app. The calls of the SDK complete inside the tick of the platform on the frame thread, and each part of the plugin waits for them in a group of its own, which it forgets as it ends, so no completion reaches a part that is gone.
class EosClient final {
  public:
    // The interfaces of the platform, which stay valid until the platform is released.
    struct Interfaces {
        EOS_HAuth auth = nullptr;
        EOS_HConnect connect = nullptr;
        EOS_HP2P p2p = nullptr;
        EOS_HLobby lobby = nullptr;
        EOS_HAchievements achievements = nullptr;
        EOS_HStats stats = nullptr;
        EOS_HLeaderboards leaderboards = nullptr;
        EOS_HUI ui = nullptr;
        EOS_HUserInfo userInfo = nullptr;
    };

    // The user that signed in: the Epic account when the user signed in with one, and the product user that every service of the game knows, with its id as text and the name that the services show.
    struct User {
        EOS_EpicAccountId epic = nullptr;
        EOS_ProductUserId product = nullptr;
        std::string id;
        std::string name;
    };

    using Completion = std::function<void(const void* info)>;
    using Writer = std::function<void(std::string_view message)>;

    EosClient() = default;
    EosClient(const EosClient&) = delete;
    EosClient& operator=(const EosClient&) = delete;

    // Starts the SDK and its platform with the settings of the product, and answers false with the reason in `failure` when the app runs without them.
    [[nodiscard]] bool start(const EosSettings& value, std::string& failure, EOS_LogMessageFunc logger, Writer warning);

    // Keeps the reason that the app runs without the SDK, such as a parameter of the plugin without a value, which every call answers, and makes it final.
    void refuse(std::string failure);
    void shutdown();

    [[nodiscard]] bool isRunning() const {
        return platform != nullptr;
    }

    // Answers whether a start found the platform ready for the SDK or the settings were refused, after which its outcome is final and no later start runs.
    [[nodiscard]] bool hasStarted() const {
        return started;
    }

    [[nodiscard]] const std::string& getReason() const {
        return reason;
    }

    [[nodiscard]] const EosApi& getApi() const {
        return api;
    }

    [[nodiscard]] const Interfaces& getInterfaces() const {
        return interfaces;
    }

    [[nodiscard]] const EosSystem& getSystem() const {
        return system;
    }

    [[nodiscard]] EOS_HPlatform getPlatform() const {
        return platform;
    }

    [[nodiscard]] const User& getUser() const {
        return user;
    }

    [[nodiscard]] bool isSignedIn() const {
        return user.product != nullptr;
    }

    void setUser(User value) {
        user = std::move(value);
    }

    // Runs the work that the SDK queued and the completions of its calls, on the frame thread.
    void tick();

    // Makes a group of waits, which `forget` ends at once.
    [[nodiscard]] std::uint64_t createGroup();
    void forget(std::uint64_t group);

    // Answers the client data of a call of the SDK whose callback is `complete<Info>`, which calls the completion once with the info of the call when the operation completes.
    template <typename Info> [[nodiscard]] void* await(std::uint64_t group, Completion completion) {
        auto pending = std::make_unique<Pending>(Pending{this, group, std::move(completion)});
        void* data = pending.get();
        pendings.emplace(data, std::move(pending));
        return data;
    }

    // The callback of every call of the SDK, which skips the steps that do not complete the operation, such as the steps of a sign-in that waits for the person.
    template <typename Info> static void EOS_CALL complete(const Info* info) {
        auto* pending = static_cast<Pending*>(info->ClientData);
        if (pending->client->api.resultIsOperationComplete(info->ResultCode) == EOS_FALSE) {
            return;
        }

        pending->client->finish(info->ClientData, info);
    }

    // Answers the text of a product user, or an empty text for none.
    [[nodiscard]] std::string toText(EOS_ProductUserId id) const;

    // Answers the product user of a text, or null when the text names none.
    [[nodiscard]] EOS_ProductUserId fromText(const std::string& text) const;

    // Answers the name of a result of the SDK, which the messages of the plugin show.
    [[nodiscard]] std::string describe(EOS_EResult result) const;

    // Runs a callback of the SDK and writes what it throws to the log, since no exception crosses back into the SDK.
    template <typename Function> void protect(std::string_view where, Function&& function) const noexcept {
        try {
            function();
        } catch (const std::exception& failure) {
            warn(std::string(where) + " failed: " + failure.what());
        }
    }

  private:
    struct Pending {
        EosClient* client = nullptr;
        std::uint64_t group = 0;
        Completion completion;
    };

    void finish(void* data, const void* info);
    void warn(const std::string& message) const noexcept;

    std::unique_ptr<EosModule> module;
    EosApi api;
    EosSystem system;
    EosSettings settings;
    Writer writer;
    std::string reason;
    EOS_HPlatform platform = nullptr;
    bool started = false;
    Interfaces interfaces;
    User user;
    std::uint64_t nextGroup = 1;
    std::map<void*, std::unique_ptr<Pending>> pendings;
};

} // namespace epic_online_services_plugin
