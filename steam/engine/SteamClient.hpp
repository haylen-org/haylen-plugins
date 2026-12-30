#pragma once

#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <steam/isteamnetworkingmessages.h>
#include <steam/isteamnetworkingutils.h>
#include <steam/steam_api.h>

#include "SteamModule.hpp"
#include "haylen/contract/HaylenContract.h"

namespace steam_plugin {

// The client of Steam for the whole process: it loads the Steam API library, starts the API before the first engine, finds the interfaces of the SDK and dispatches the callbacks of Steam by hand on the frame thread, so every part of the plugin hears them without the global objects of the SDK. Each part listens and waits for calls in a group of its own, which it forgets as it ends, so no callback reaches a part that is gone.
class SteamClient final {
  public:
    // The interfaces of the SDK that the plugin uses, which stay valid until the API shuts down.
    struct Interfaces {
        ISteamUser* user = nullptr;
        ISteamFriends* friends = nullptr;
        ISteamUtils* utils = nullptr;
        ISteamApps* apps = nullptr;
        ISteamUserStats* stats = nullptr;
        ISteamRemoteStorage* storage = nullptr;
        ISteamUGC* workshop = nullptr;
        ISteamMatchmaking* matchmaking = nullptr;
        ISteamNetworkingMessages* messages = nullptr;
        ISteamNetworkingUtils* networking = nullptr;
        ISteamInput* input = nullptr;
    };

    // What the start of the API found: a running client, a relaunch through Steam that the process must end for, or the reason Steam is not there.
    enum class Start { Running, Relaunch, Unavailable };

    using Listener = std::function<void(const void* data)>;
    using Completion = std::function<void(const void* data, bool failed)>;
    using Writer = std::function<void(std::string_view message)>;

    // Loads the library and starts the API for the app that the parameters of the plugin name, and answers why it did not in `reason`. The writer takes the failures that no caller hears.
    [[nodiscard]] Start start(const HaylenVariant& parameters, std::string& reason, Writer warning);
    void shutdown();

    [[nodiscard]] bool isRunning() const {
        return running;
    }

    [[nodiscard]] const std::string& getReason() const {
        return reason;
    }

    [[nodiscard]] const Interfaces& getInterfaces() const {
        return interfaces;
    }

    [[nodiscard]] AppId_t getAppId() const;

    // Makes a group of listeners and waits, which `forget` ends at once.
    [[nodiscard]] std::uint64_t createGroup();
    void forget(std::uint64_t group);

    // Calls the listener with the struct of every callback of the id, such as `LobbyChatUpdate_t::k_iCallback`.
    void listen(std::uint64_t group, int callback, Listener listener);

    // Calls the completion once with the result of an asynchronous call of the SDK, whose struct has the callback id `expected`.
    void await(std::uint64_t group, SteamAPICall_t call, int expected, Completion completion);

    // Runs the callbacks that Steam queued, on the frame thread.
    void dispatch();

    // Runs code of the plugin or of the app that a callback of Steam calls, whose failure goes to the log, so the callbacks after it still run.
    template <typename Function> void protect(std::string_view where, Function&& function) const {
        try {
            function();
        } catch (const std::exception& failure) {
            writer(std::string(where) + " failed: " + failure.what());
        }
    }

  private:
    // Steam gives up a session that does not stand within 10 seconds, while a program that just started may look for the relay network of Steam for longer.
    static constexpr std::int32_t kSessionMilliseconds = 60'000;

    using InitFunction = ESteamAPIInitResult(const char* versions, SteamErrMsg* message);
    using RestartFunction = bool(std::uint32_t app);
    using ShutdownFunction = void();
    using UserFunction = HSteamUser();
    using PipeFunction = HSteamPipe();
    using InterfaceFunction = void*(HSteamUser user, const char* version);
    using DispatchInitFunction = void();
    using RunFrameFunction = void(HSteamPipe pipe);
    using NextCallbackFunction = bool(HSteamPipe pipe, CallbackMsg_t* message);
    using FreeCallbackFunction = void(HSteamPipe pipe);
    using CallResultFunction = bool(HSteamPipe pipe, SteamAPICall_t call, void* result, int size, int expected, bool* failed);

    struct Listening {
        std::uint64_t group = 0;
        int callback = 0;
        Listener listener;
    };

    struct Waiting {
        std::uint64_t group = 0;
        int expected = 0;
        Completion completion;
    };

    // The Steam app id of the parameter `appId`, which the start of the API and the relaunch through Steam take.
    [[nodiscard]] static std::optional<AppId_t> readAppId(const HaylenVariant& parameters, std::string& failure);

    // Tells the person why Steam did not start and what to do, with what Steam itself said.
    [[nodiscard]] static std::string describe(ESteamAPIInitResult code, std::string_view message);

    [[nodiscard]] bool resolve();
    [[nodiscard]] static std::string getVersions();
    void findInterfaces();
    void complete(const SteamAPICallCompleted_t& completed);
    void deliver(int callback, const void* data);

    std::unique_ptr<SteamModule> module;
    Writer writer;
    std::string reason;
    bool running = false;
    HSteamPipe pipe = 0;
    Interfaces interfaces;
    std::uint64_t nextGroup = 1;
    std::vector<Listening> listeners;
    std::vector<Listening> delivering;
    std::map<SteamAPICall_t, Waiting> waits;
    std::vector<std::uint8_t> result;

    InitFunction* init = nullptr;
    RestartFunction* restart = nullptr;
    ShutdownFunction* shutdownApi = nullptr;
    UserFunction* getUser = nullptr;
    PipeFunction* getPipe = nullptr;
    InterfaceFunction* findInterface = nullptr;
    DispatchInitFunction* dispatchInit = nullptr;
    RunFrameFunction* runFrame = nullptr;
    NextCallbackFunction* nextCallback = nullptr;
    FreeCallbackFunction* freeCallback = nullptr;
    CallResultFunction* callResult = nullptr;
};

} // namespace steam_plugin
