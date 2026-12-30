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
#include "haylen/test/FakeCoreStageHooks.hpp"
#include "haylen/test/FakeNetAuthenticators.hpp"
#include "haylen/test/FakeNetMatchmakers.hpp"
#include "haylen/test/FakeNetTransports.hpp"
#include "haylen/test/FakePlatformBridgeHandlers.hpp"
#include "haylen/test/FakePlatformNativeReplies.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/EpicOnlineServicesEngine.hpp"

namespace epic_online_services_plugin {

// Runs the engine part through its process entry with the fakes of the services of the kernel and of an engine, and with the parameters of the plugin that each test sets, every one with a value but the one that the test leaves out.
class EpicOnlineServicesEngineTest : public testing::Test {
  protected:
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
        harness.provide(HAYLEN_CORE_PLUGIN_PARAMETERS_SERVICE, parameters.getObject());
        harness.provide(HAYLEN_CORE_FRAMES_SERVICE, frames.getObject());
        harness.provide(HAYLEN_CORE_STAGE_HOOKS_SERVICE, hooks.getObject());
        harness.provide(HAYLEN_NET_TRANSPORTS_SERVICE, transports.getObject());
        harness.provide(HAYLEN_NET_MATCHMAKERS_SERVICE, matchmakers.getObject());
        harness.provide(HAYLEN_NET_AUTHENTICATORS_SERVICE, authenticators.getObject());
        harness.provide(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, handlers.getObject());
        harness.provide(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, replies.getObject());
    }

    void setParametersWithout(std::string_view left) {
        std::vector<std::pair<std::string, haylen::core::Variant>> entries;
        for (const std::string_view name : {"clientId", "clientSecret", "deploymentId", "productId", "productName", "productVersion", "sandboxId"}) {
            if (name != left) {
                entries.emplace_back(std::string(name), haylen::core::Variant::fromString("value-of-" + std::string(name)));
            }
        }

        // clang-format off
        parameters.answers.get = [this, values = haylen::core::Variant::fromMap(std::move(entries))](std::string_view plugin) {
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
    haylen::test::FakeCorePluginParameters parameters;
    haylen::test::FakeCoreFrames frames;
    haylen::test::FakeCoreStageHooks hooks;
    haylen::test::FakeNetTransports transports;
    haylen::test::FakeNetMatchmakers matchmakers;
    haylen::test::FakeNetAuthenticators authenticators;
    haylen::test::FakePlatformBridgeHandlers handlers;
    haylen::test::FakePlatformNativeReplies replies;
    std::vector<std::string> warnings;
    std::vector<std::string> joined;
    std::string askedPlugin;
    haylen::test::PluginHarness harness{&haylen_plugin_epic_online_services_process};
};

// An app whose parameters lack a setting of the product runs without the service, and the log names the parameter before the library of the SDK loads.
TEST_F(EpicOnlineServicesEngineTest, AnAppWithoutAProductIdRunsWithoutTheServiceAndSaysWhy) {
    setParametersWithout("productId");

    harness.start();

    EXPECT_EQ(askedPlugin, "epic-online-services");
    EXPECT_EQ(warnings, (std::vector<std::string>{"The parameter \"productId\" of the plugin \"epic-online-services\" has no value. Give it the value that the Developer Portal of Epic shows in \"haylen.json\"."}));
}

// The client secret is a secret parameter that only the environment of the build gives, so its sentence names that variable instead of "haylen.json".
TEST_F(EpicOnlineServicesEngineTest, AClientSecretThatTheBuildLackedNamesItsVariable) {
    setParametersWithout("clientSecret");

    harness.start();

    EXPECT_EQ(warnings, (std::vector<std::string>{"The secret parameter \"clientSecret\" of the plugin \"epic-online-services\" has no value. Set the environment variable that it names in \"haylen.json\", or \"EOS_CLIENT_SECRET\" without one, to the secret of the client that the Developer Portal of Epic shows, then build the app again."}));
}

// The names that the module of the plugin hands to `haylen.net` reach the network of the engine, also while the service is not there.
TEST_F(EpicOnlineServicesEngineTest, JoinsTheNetworkOfTheEngineUnderItsNames) {
    setParametersWithout("productId");

    harness.start();

    EXPECT_EQ(joined, (std::vector<std::string>{"epic-online-services.Network", "epic-online-services.Lobbies", "epic-online-services.Account"}));
}

// An app whose network took no matchmaker would only learn it as it hosts a lobby, so the start fails with the reason of the network.
TEST_F(EpicOnlineServicesEngineTest, ANetworkThatRefusesTheMatchmakerStopsTheApp) {
    setParametersWithout("productId");
    matchmakers.answers.add = [](std::string_view, haylen::net::MatchmakerClient, HaylenOwner) -> HaylenHandle { throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The network is full."); };

    try {
        harness.start();
        FAIL() << "The plugin started.";
    } catch (const std::runtime_error& failure) {
        EXPECT_NE(std::string_view(failure.what()).find("The network is full."), std::string_view::npos) << failure.what();
    }
}

} // namespace epic_online_services_plugin
