#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/test/FakeCoreFrames.hpp"
#include "haylen/test/FakeCoreLifetimes.hpp"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/FakeCorePluginParameters.hpp"
#include "haylen/test/FakeCoreStageHooks.hpp"
#include "haylen/test/FakePlatformBridgeHandlers.hpp"
#include "haylen/test/FakePlatformNativeReplies.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/EpicOnlineServicesEngine.hpp"

namespace epic_online_services_plugin {

// Runs the engine part through its process entry with the fakes of the services of the kernel and of an engine, and with the parameters of the plugin that each test sets, every one with a value but the one that the test leaves out.
class EpicOnlineServicesEngineTest : public testing::Test {
  protected:
    void SetUp() override {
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

    haylen::test::FakeCoreLog log;
    haylen::test::FakeCoreLifetimes lifetimes;
    haylen::test::FakeCorePluginParameters parameters;
    haylen::test::FakeCoreFrames frames;
    haylen::test::FakeCoreStageHooks hooks;
    haylen::test::FakePlatformBridgeHandlers handlers;
    haylen::test::FakePlatformNativeReplies replies;
    std::vector<std::string> warnings;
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

    EXPECT_EQ(warnings, (std::vector<std::string>{"The secret parameter \"clientSecret\" of the plugin \"epic-online-services\" has no value. Set the environment variable \"EOS_CLIENT_SECRET\" to the secret of the client that the Developer Portal of Epic shows, then build the app again."}));
}

} // namespace epic_online_services_plugin
