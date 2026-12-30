#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/test/FakeCoreFrames.hpp"
#include "haylen/test/FakeCoreLifetimes.hpp"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/FakeCorePluginParameters.hpp"
#include "haylen/test/FakeCoreProcess.hpp"
#include "haylen/test/FakeCoreStageHooks.hpp"
#include "haylen/test/FakeNetAuthenticators.hpp"
#include "haylen/test/FakeNetMatchmakers.hpp"
#include "haylen/test/FakeNetTransports.hpp"
#include "haylen/test/FakePlatformBridgeHandlers.hpp"
#include "haylen/test/FakePlatformNativeReplies.hpp"
#include "haylen/test/FakePlatformTextInput.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/SteamEngine.hpp"

namespace steam_plugin {

// Runs the engine part through its process entry with the fakes of the services of the kernel and of an engine, and with the parameters of the plugin that each test sets.
class SteamEngineTest : public testing::Test {
  protected:
    static constexpr std::string_view kMissingAppId = "The parameter \"appId\" of the plugin \"steam\" holds no Steam app id. Give it the app id that Steamworks shows on the page of the app, a whole number such as 480, in \"haylen.json\".";

    void SetUp() override {
        transports.answers.add = [this](std::string_view name, haylen::net::TransportClient, HaylenOwner) { return join(name); };
        matchmakers.answers.add = [this](std::string_view name, haylen::net::MatchmakerClient, HaylenOwner) { return join(name); };
        authenticators.answers.add = [this](std::string_view name, haylen::net::AuthenticatorClient, HaylenOwner) { return join(name); };
        lifetimes.answers.create = [](const haylen::core::LifetimesClient::Options&) { return HaylenOwner{7}; };
        // clang-format off
        log.answers.write = [this](const haylen::core::LogClient::Record& record) {
            if (record.level == haylen::core::LogClient::Level::Warning) {
                warnings.emplace_back(record.message);
            }
        };
        // clang-format on
        harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
        harness.provide(HAYLEN_CORE_LIFETIMES_SERVICE, lifetimes.getObject());
        harness.provide(HAYLEN_CORE_PROCESS_SERVICE, process.getObject());
        harness.provide(HAYLEN_CORE_PLUGIN_PARAMETERS_SERVICE, parameters.getObject());
        harness.provide(HAYLEN_CORE_FRAMES_SERVICE, frames.getObject());
        harness.provide(HAYLEN_CORE_STAGE_HOOKS_SERVICE, hooks.getObject());
        harness.provide(HAYLEN_NET_TRANSPORTS_SERVICE, transports.getObject());
        harness.provide(HAYLEN_NET_MATCHMAKERS_SERVICE, matchmakers.getObject());
        harness.provide(HAYLEN_NET_AUTHENTICATORS_SERVICE, authenticators.getObject());
        harness.provide(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, handlers.getObject());
        harness.provide(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, replies.getObject());
        harness.provide(HAYLEN_PLATFORM_TEXT_INPUT_SERVICE, textInput.getObject());
    }

    void setParameters(haylen::core::Variant values) {
        // clang-format off
        parameters.answers.get = [this, values = std::move(values)](std::string_view plugin) {
            askedPlugin = plugin;
            return values;
        };
        // clang-format on
    }

    HaylenHandle join(std::string_view name) {
        joined.emplace_back(name);
        return static_cast<HaylenHandle>(joined.size());
    }

    haylen::test::FakeCoreLog log;
    haylen::test::FakeCoreLifetimes lifetimes;
    haylen::test::FakeCoreProcess process;
    haylen::test::FakeCorePluginParameters parameters;
    haylen::test::FakeCoreFrames frames;
    haylen::test::FakeCoreStageHooks hooks;
    haylen::test::FakeNetTransports transports;
    haylen::test::FakeNetMatchmakers matchmakers;
    haylen::test::FakeNetAuthenticators authenticators;
    haylen::test::FakePlatformBridgeHandlers handlers;
    haylen::test::FakePlatformNativeReplies replies;
    haylen::test::FakePlatformTextInput textInput;
    std::vector<std::string> warnings;
    std::vector<std::string> joined;
    std::string askedPlugin;
    haylen::test::PluginHarness harness{&haylen_plugin_steam_process};
};

// An app whose parameters name no app id runs without Steam, and the log says which parameter to give and what it holds.
TEST_F(SteamEngineTest, AnAppWithoutAnAppIdRunsWithoutSteamAndSaysWhy) {
    setParameters(haylen::core::Variant::fromMap({}));

    harness.start();

    EXPECT_EQ(askedPlugin, "steam");
    EXPECT_EQ(warnings, (std::vector<std::string>{std::string(kMissingAppId)}));
    EXPECT_TRUE(process.calls.empty());
}

// A Steam app id is above 0, so an app id of 0 leaves the app without Steam as a missing one does, before the Steam API library loads.
TEST_F(SteamEngineTest, AnAppIdOfZeroRunsWithoutSteamAndSaysWhy) {
    setParameters(haylen::core::Variant::fromMap({{"appId", haylen::core::Variant::fromInteger(0)}}));

    harness.start();

    EXPECT_EQ(warnings, (std::vector<std::string>{std::string(kMissingAppId)}));
    EXPECT_TRUE(process.calls.empty());
}

// The names that the module of the plugin hands to `haylen.net` reach the network of the engine, also while the service is not there.
TEST_F(SteamEngineTest, JoinsTheNetworkOfTheEngineUnderItsNames) {
    setParameters(haylen::core::Variant::fromMap({}));

    harness.start();

    EXPECT_EQ(joined, (std::vector<std::string>{"steam.Network", "steam.Lobbies", "steam.Account"}));
}

// An app whose network took no matchmaker would only learn it as it hosts a lobby, so the start fails with the reason of the network.
TEST_F(SteamEngineTest, ANetworkThatRefusesTheMatchmakerStopsTheApp) {
    setParameters(haylen::core::Variant::fromMap({}));
    matchmakers.answers.add = [](std::string_view, haylen::net::MatchmakerClient, HaylenOwner) -> HaylenHandle { throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The network is full."); };

    try {
        harness.start();
        FAIL() << "The plugin started.";
    } catch (const std::runtime_error& failure) {
        EXPECT_NE(std::string_view(failure.what()).find("The network is full."), std::string_view::npos) << failure.what();
    }
}

} // namespace steam_plugin
