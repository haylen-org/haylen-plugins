#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/test/FakeCoreEvents.hpp"
#include "haylen/test/FakeCoreLifetimes.hpp"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/FakeCoreTypes.hpp"
#include "haylen/test/FakePlatformNativeHandles.hpp"
#include "haylen/test/FakePlatformWindow.hpp"
#include "haylen/test/FakeXrRuntimes.hpp"
#include "haylen/test/FakeXrTracking.hpp"
#include "haylen/test/PluginHarness.hpp"

#include "../engine/AugmentedRealityEngine.hpp"
#include "FakeArPlatform.hpp"

extern "C" HaylenResult haylen_plugin_augmented_reality(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace augmented_reality_plugin {

// Runs the engine part through its entry with the fakes of the services of an engine and with a system that the test makes up, and opens sessions as the XR of an engine opens them.
class AugmentedRealityEngineTest : public testing::Test {
  protected:
    using Runtime = haylen::xr::RuntimeClient;
    using Session = haylen::xr::SessionClient;
    using Tracking = haylen::xr::TrackingClient;

    static constexpr std::string_view kStage = "haylen.stage.platform";
    static constexpr float kNear = 0.0001F;

    void SetUp() override {
        system = {};
        lifetimes.answers.create = [](const haylen::core::LifetimesClient::Options&) { return HaylenOwner{7}; };
        types.answers.find = [](std::string_view name) { return name == "AppBackground" ? 1U : 2U; };
        window.answers.getFramebufferSize = [] { return haylen::math::Vec2(1170.0F, 2532.0F); };
        // clang-format off
        events.answers.listen = [this](std::uint32_t type, HaylenCallback listener, const haylen::core::EventsClient::ListenOptions& options) {
            EXPECT_EQ(options.owner, HaylenOwner{7});
            (type == 1U ? background : foreground) = listener;
        };
        log.answers.write = [this](const haylen::core::LogClient::Record& record) { logged.emplace_back(record.message); };
        runtimes.answers.add = [this](haylen::xr::RuntimeClient added, HaylenOwner) {
            runtime = added;
            return HaylenHandle{3};
        };
        // clang-format on

        harness.provide(HAYLEN_CORE_LIFETIMES_SERVICE, lifetimes.getObject());
        harness.provide(HAYLEN_CORE_TYPES_SERVICE, types.getObject());
        harness.provide(HAYLEN_CORE_EVENTS_SERVICE, events.getObject());
        harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
        harness.provide(HAYLEN_PLATFORM_WINDOW_SERVICE, window.getObject());
        harness.provide(HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, handles.getObject());
    }

    void TearDown() override {
        if (session.isPresent()) {
            session.release();
        }
    }

    void start() {
        harness.provide(HAYLEN_XR_RUNTIMES_SERVICE, runtimes.getObject());
        harness.start();
    }

    void open(std::span<const HaylenString> required = {}, Session::Space space = Session::Space::Local) {
        const Runtime::Request request{.mode = Runtime::Mode::ImmersiveAr, .space = space, .required = required};
        // clang-format off
        session = runtime.open(request, haylen::core::ContractCallback::make<Session::Event>([this](const Session::Event& event) {
            reports.push_back({event.kind, event.state, std::string(event.message)});
        }), Tracking(tracking.getObject()));
        // clang-format on
    }

    // Opens a session and moves it to the frame in which it runs.
    void run(std::span<const HaylenString> required = {}, Session::Space space = Session::Space::Local) {
        start();
        open(required, space);
        step(2);
        ASSERT_EQ(session.getState(), Session::State::Focused);
    }

    void step(int frames = 1) {
        for (int frame = 0; frame < frames; ++frame) {
            harness.run(kStage);
        }
    }

    std::vector<Runtime::Support> askSupport(Runtime::Mode mode, std::string& reason) {
        std::vector<Runtime::Support> answers;
        // clang-format off
        runtime.getSupport(mode, haylen::core::ContractCallback::make<Runtime::Support>([&](const Runtime::Support& support) {
            reason = support.reason;
            answers.push_back({.state = support.state});
        }));
        // clang-format on
        step();
        return answers;
    }

    template <typename Call> static std::string fail(Call&& call) {
        try {
            call();
        } catch (const haylen::core::ContractError& error) {
            return error.what();
        }

        return "The call passed.";
    }

    struct Report {
        Session::EventKind kind{};
        Session::State state{};
        std::string message;
    };

    FakeArPlatform::System& system = FakeArPlatform::getSystem();
    FakeArTracker::Scene& scene = system.scene;
    HaylenCallback background{};
    HaylenCallback foreground{};
    std::vector<std::string> logged;
    std::vector<Report> reports;
    haylen::xr::RuntimeClient runtime;
    Session session;
    haylen::test::FakeCoreLifetimes lifetimes;
    haylen::test::FakeCoreTypes types;
    haylen::test::FakeCoreEvents events;
    haylen::test::FakeCoreLog log;
    haylen::test::FakePlatformWindow window;
    haylen::test::FakePlatformNativeHandles handles;
    haylen::test::FakeXrRuntimes runtimes;
    haylen::test::FakeXrTracking tracking;
    haylen::test::PluginHarness harness{&haylen_plugin_augmented_reality};
};

TEST_F(AugmentedRealityEngineTest, AddsItsRuntimeUntilTheEngineStops) {
    start();
    EXPECT_EQ(runtime.getName(), "fakeAr");

    harness.stop();
    EXPECT_EQ(std::ranges::count(lifetimes.calls, "end"), 1);
}

TEST_F(AugmentedRealityEngineTest, AddsNoRuntimeToAnAppWithoutXr) {
    harness.start();
    step();
    EXPECT_FALSE(runtime.isPresent());
    EXPECT_TRUE(lifetimes.calls.empty());
}

TEST_F(AugmentedRealityEngineTest, AnswersTheSupportOnceTheSystemKnowsIt) {
    start();
    system.support = {.state = ArInquiry::State::Waiting, .message = {}};
    std::string reason;
    EXPECT_TRUE(askSupport(Runtime::Mode::ImmersiveVr, reason).size() == 1 && reason == "The plugin \"augmented-reality\" opens only sessions of the mode \"immersiveAr\".");

    std::vector<haylen::platform::AnswerState> answers;
    // clang-format off
    runtime.getSupport(Runtime::Mode::ImmersiveAr, haylen::core::ContractCallback::make<Runtime::Support>([&](const Runtime::Support& support) { answers.push_back(support.state); }));
    // clang-format on
    step(3);
    EXPECT_TRUE(answers.empty());

    system.support.state = ArInquiry::State::Prompt;
    step(2);
    EXPECT_EQ(answers, std::vector{haylen::platform::AnswerState::Prompt});
}

TEST_F(AugmentedRealityEngineTest, TellsWhyADeviceRunsNoAugmentedReality) {
    start();
    system.support = {.state = ArInquiry::State::Unsupported, .message = "This device runs no augmented reality."};
    std::string reason;
    const std::vector<Runtime::Support> answers = askSupport(Runtime::Mode::ImmersiveAr, reason);
    ASSERT_EQ(answers.size(), 1U);
    EXPECT_EQ(answers[0].state, haylen::platform::AnswerState::Unsupported);
    EXPECT_EQ(reason, "This device runs no augmented reality.");
}

// The session waits for the person in the state "idle", and each state shows for a frame.
TEST_F(AugmentedRealityEngineTest, OpensWithTheFirstImageOfTheCameraAndEndsAfterAClose) {
    start();
    system.access.state = ArInquiry::State::Waiting;
    open();
    step(3);
    EXPECT_EQ(session.getState(), Session::State::Idle);
    EXPECT_TRUE(reports.empty());
    EXPECT_FALSE(scene.living);

    system.access.state = ArInquiry::State::Granted;
    step();
    EXPECT_EQ(session.getState(), Session::State::Ready);
    EXPECT_TRUE(scene.living);

    scene.blind = true;
    step(2);
    EXPECT_EQ(session.getState(), Session::State::Ready);
    scene.blind = false;
    step();
    EXPECT_EQ(session.getState(), Session::State::Focused);

    session.close();
    step();
    EXPECT_EQ(session.getState(), Session::State::Stopping);
    EXPECT_FALSE(scene.living);
    step(2);
    EXPECT_EQ(session.getState(), Session::State::Ended);
    EXPECT_EQ(reports.size(), 4U);
}

TEST_F(AugmentedRealityEngineTest, RefusesTheSessionWithoutTheCamera) {
    start();
    system.access = {.state = ArInquiry::State::Denied, .message = "The person keeps the camera from the app."};
    open();
    step(2);
    ASSERT_EQ(reports.size(), 1U);
    EXPECT_EQ(reports[0].kind, Session::EventKind::Denied);
    EXPECT_EQ(reports[0].message, "The person keeps the camera from the app.");
    EXPECT_EQ(session.getState(), Session::State::Ended);
}

TEST_F(AugmentedRealityEngineTest, RefusesASessionThatRequiresWhatTheDeviceLacks) {
    start();
    system.lacked = "meshDetection";
    const std::array required{HaylenString{"meshDetection", 13}};
    open(required);
    step();
    ASSERT_EQ(reports.size(), 1U);
    EXPECT_EQ(reports[0].kind, Session::EventKind::Unsupported);
    EXPECT_EQ(reports[0].message, "This device lacks \"meshDetection\".");
}

TEST_F(AugmentedRealityEngineTest, RefusesWhatNoPhoneOffers) {
    start();
    const std::array required{HaylenString{"handTracking", 12}};
    EXPECT_EQ(fail([&] { open(required); }), "The plugin \"augmented-reality\" has no feature \"handTracking\", which the session requires.");
    EXPECT_EQ(fail([&] { open({}, Session::Space::Stage); }), "A session of the plugin \"augmented-reality\" takes the space \"local\", \"localFloor\" or \"unbounded\", since a phone in a room has no space \"stage\" and the space \"viewer\" moves with it.");
}

TEST_F(AugmentedRealityEngineTest, EndsAndLogsWhyOnceTheSystemStopsTracking) {
    run();
    scene.beforeRead = [] { throw ArFailure(HAYLEN_RESULT_FAILED, "Another app took the camera."); };
    step();
    EXPECT_EQ(session.getState(), Session::State::Lost);
    EXPECT_FALSE(scene.living);
    EXPECT_EQ(logged, std::vector<std::string>{"Another app took the camera."});
    step();
    EXPECT_EQ(session.getState(), Session::State::Ended);
}

TEST_F(AugmentedRealityEngineTest, LetsGoOfTheCameraInTheBackground) {
    run();
    EXPECT_TRUE(session.beginFrame().shouldRender);
    scene.sight.time = 5.0;
    ASSERT_EQ(background.invoke(background.user, nullptr, nullptr), HAYLEN_RESULT_OK);
    step();
    EXPECT_FALSE(session.beginFrame().shouldRender);

    ASSERT_EQ(foreground.invoke(foreground.user, nullptr, nullptr), HAYLEN_RESULT_OK);
    step();
    const Session::Frame frame = session.beginFrame();
    EXPECT_TRUE(frame.shouldRender);
    EXPECT_DOUBLE_EQ(frame.displayTime, 5.0);
    EXPECT_EQ(frame.viewCount, 1U);
    EXPECT_EQ(scene.calls, (std::vector<std::string>{"pause", "resume"}));
}

// The space "local" starts at the device and stands upright, so a device that starts turned and tilted down looks down along its negative z axis.
TEST_F(AugmentedRealityEngineTest, PlacesTheViewInASpaceThatStandsWhereTheDeviceStarted) {
    const float half = std::numbers::pi_v<float> * 0.25F;
    scene.sight.viewer = ArPose({2.0F, 1.5F, 3.0F}, {0.0F, std::sin(half), 0.0F, std::cos(half)});
    scene.sight.lens = {.left = -0.5F, .right = 0.5F, .top = 1.0F, .bottom = -1.0F};
    run();

    const Session::View first = session.getView(0);
    EXPECT_NEAR(first.pose.position.x, 0.0F, kNear);
    EXPECT_NEAR(first.pose.position.y, 0.0F, kNear);
    EXPECT_NEAR(first.pose.position.z, 0.0F, kNear);
    EXPECT_NEAR(first.pose.orientation.w, 1.0F, kNear);
    EXPECT_NEAR(first.fov.x, -std::atan(0.5F), kNear);
    EXPECT_NEAR(first.fov.w, -std::numbers::pi_v<float> * 0.25F, kNear);
    EXPECT_EQ(first.width, 1170U);
    EXPECT_FLOAT_EQ(scene.size.y, 2532.0F);

    // A device that turned a quarter to the left looks along the negative x axis of the world, which is ahead in the space.
    scene.sight.viewer = ArPose({1.0F, 1.5F, 3.0F}, scene.sight.viewer.getOrientation());
    step();
    EXPECT_NEAR(session.getView(0).pose.position.z, -1.0F, kNear);
}

// The floor lies under a standing person until the system finds it, and everything goes out again once the spaces on it move.
TEST_F(AugmentedRealityEngineTest, MovesTheSpacesOnTheFloorOnceTheSystemFindsIt) {
    std::vector<bool> everything;
    scene.publish = [&everything](ArPublisher&, bool all) { everything.push_back(all); };
    scene.sight.viewer = ArPose({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    run({}, Session::Space::LocalFloor);
    EXPECT_NEAR(session.getView(0).pose.position.y, 1.4F, kNear);

    scene.floor = -1.1F;
    step();
    EXPECT_NEAR(session.getView(0).pose.position.y, 1.1F, kNear);
    EXPECT_NEAR(session.locate(Session::Space::LocalFloor, Session::Space::Local).pose.position.y, -1.1F, kNear);

    // A table right under the device and a floor that moves by less than a finger leave the spaces alone.
    scene.floor = -0.2F;
    step();
    scene.floor = -1.11F;
    step();
    EXPECT_NEAR(session.getView(0).pose.position.y, 1.1F, kNear);
    EXPECT_EQ(everything, (std::vector<bool>{true, true, false, false}));
}

// The spaces follow a device that the system does not track yet, so the image of its camera shows from the first frame.
TEST_F(AugmentedRealityEngineTest, SettlesItsSpacesInTheFirstTrackedFrame) {
    scene.sight.tracked = false;
    scene.sight.viewer = ArPose({4.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    run();
    EXPECT_NEAR(session.getView(0).pose.position.x, 0.0F, kNear);
    EXPECT_FALSE(session.locate(Session::Space::Viewer, Session::Space::Local).tracked);

    scene.sight.tracked = true;
    scene.sight.viewer = ArPose({5.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    step();
    scene.sight.viewer = ArPose({7.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    step();
    EXPECT_NEAR(session.getView(0).pose.position.x, 2.0F, kNear);
}

TEST_F(AugmentedRealityEngineTest, PublishesTheHitsOfARayNearestFirst) {
    std::vector<Tracking::Hit> hits;
    std::uint64_t answered = 0;
    // clang-format off
    tracking.answers.setHits = [&](std::uint64_t test, std::span<const HaylenXrTrackingHit> values) {
        answered = test;
        hits.clear();
        for (const HaylenXrTrackingHit& value : values) {
            hits.push_back(Tracking::Hit::fromC(value));
        }
    };
    // clang-format on
    const std::array required{HaylenString{"hitTest", 7}};
    scene.sight.viewer = ArPose({1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    run(required);

    const std::uint64_t test = session.addHitTest({.space = Session::Space::Viewer, .origin = {0.0F, 0.0F, 0.0F}, .direction = {0.0F, 0.0F, -2.0F}, .kinds = 1U});
    scene.hits = {{.pose = ArPose({1.0F, 0.0F, -3.0F}, {0.0F, 0.0F, 0.0F, 1.0F}), .kind = HAYLEN_XR_SESSION_HIT_KIND_DEPTH, .plane = 0}, {.pose = ArPose({1.0F, 0.0F, -2.0F}, {0.0F, 0.0F, 0.0F, 1.0F}), .kind = HAYLEN_XR_SESSION_HIT_KIND_PLANE, .plane = 9}};
    step();
    EXPECT_EQ(answered, test);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_NEAR(hits[0].distance, 2.0F, kNear);
    EXPECT_EQ(hits[0].plane, 9U);
    EXPECT_NEAR(hits[0].pose.position.x, 0.0F, kNear);
    EXPECT_NEAR(hits[1].distance, 3.0F, kNear);
    EXPECT_NEAR(scene.origin.x, 1.0F, kNear);
    EXPECT_NEAR(scene.direction.z, -1.0F, kNear);
    EXPECT_EQ(scene.kinds, 1U);

    scene.sight.tracked = false;
    step();
    EXPECT_TRUE(hits.empty());

    session.removeHitTest(test);
    EXPECT_NE(fail([&] { session.removeHitTest(test); }), "The call passed.");
}

TEST_F(AugmentedRealityEngineTest, TakesHitTestsOnlyWithTheirFeature) {
    run();
    EXPECT_EQ(fail([&] { static_cast<void>(session.addHitTest({.space = Session::Space::Viewer, .direction = {0.0F, 0.0F, -1.0F}, .kinds = 1U})); }), "The session takes no hit tests, since it was opened without the feature \"hitTest\". Add it to \"required\" or \"optional\" of \"xr.requestSessionAsync\".");
}

TEST_F(AugmentedRealityEngineTest, FixesAnchorsInTheWorldOfTheSystem) {
    scene.sight.viewer = ArPose({1.0F, 2.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    run();
    const std::uint64_t anchor = session.addAnchor({.position = {0.0F, 0.0F, -1.0F}});
    ASSERT_EQ(scene.anchors.size(), 1U);
    EXPECT_NEAR(scene.anchors[0].getPosition().x, 1.0F, kNear);
    EXPECT_NEAR(scene.anchors[0].getPosition().y, 2.0F, kNear);
    EXPECT_NEAR(scene.anchors[0].getPosition().z, -1.0F, kNear);
    session.removeAnchor(anchor);
    EXPECT_EQ(fail([&] { session.removeAnchor(99); }), "The session of the plugin \"augmented-reality\" holds no such anchor.");
}

// The tracker hands its planes out in the world of the system, and the engine takes them in the space of the session.
TEST_F(AugmentedRealityEngineTest, PublishesPlanesAndLightInTheSpaceOfTheSession) {
    Tracking::Plane plane;
    Tracking::Light light;
    std::vector<HaylenVec3> harmonics;
    tracking.answers.setPlane = [&plane](const Tracking::Plane& value, std::span<const HaylenVec2>) { plane = value; };
    // clang-format off
    tracking.answers.setLight = [&](const Tracking::Light& value, std::span<const HaylenVec3> coefficients) {
        light = value;
        harmonics.assign(coefficients.begin(), coefficients.end());
    };
    scene.publish = [](ArPublisher& publisher, bool) {
        constexpr std::array<HaylenVec2, 3> outline{{{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}};
        publisher.setPlane(4, ArPose({-3.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F}), HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_HORIZONTAL, "table", outline);
        ArHarmonics::Coefficients coefficients{};
        coefficients[3] = {1.0F, 1.0F, 1.0F};
        coefficients[8] = {0.5F, 0.5F, 0.5F};
        publisher.setLight({.ambientIntensity = 500.0F, .mainIntensity = 1000.0F, .mainDirection = {-1.0F, 0.0F, 0.0F}, .harmonics = coefficients});
        publisher.removePlane(5);
    };
    // clang-format on

    // The device looks along the negative x axis of the world, which is the negative z axis of the space.
    const float half = std::numbers::pi_v<float> * 0.25F;
    scene.sight.viewer = ArPose({-1.0F, 0.0F, 0.0F}, {0.0F, std::sin(half), 0.0F, std::cos(half)});
    run();
    EXPECT_EQ(plane.id, 4U);
    EXPECT_NEAR(plane.pose.position.x, 0.0F, kNear);
    EXPECT_NEAR(plane.pose.position.z, -2.0F, kNear);
    EXPECT_NEAR(light.mainDirection.z, -1.0F, kNear);
    ASSERT_EQ(harmonics.size(), 9U);
    EXPECT_NEAR(harmonics[3].x, 0.0F, kNear);
    EXPECT_NEAR(harmonics[2].x, 1.0F, kNear);
    EXPECT_NEAR(harmonics[8].x, 0.25F, kNear);
    EXPECT_NEAR(harmonics[6].x, 0.5F * std::numbers::sqrt3_v<float> * 0.5F, kNear);
    EXPECT_EQ(std::ranges::count(tracking.calls, "removePlane"), 0);
}

// The engine hears once that a person left, however often the tracker finds nobody.
TEST_F(AugmentedRealityEngineTest, PublishesABodyAndAFaceUntilThePersonLeaves) {
    std::vector<HaylenXrTrackingBodyJoint> joints;
    Tracking::Face face;
    std::vector<float> weights;
    bool present = true;
    // clang-format off
    tracking.answers.setBody = [&joints](std::span<const HaylenXrTrackingBodyJoint> body) { joints.assign(body.begin(), body.end()); };
    tracking.answers.setFace = [&](const Tracking::Face& value, std::span<const float> expressions) {
        face = value;
        weights.assign(expressions.begin(), expressions.end());
    };
    scene.publish = [&present](ArPublisher& publisher, bool) {
        if (!present) {
            publisher.removeBody();
            publisher.removeFace();
            return;
        }

        std::array<ArPublisher::Joint, ArPublisher::kJoints> body{};
        body[5] = {.pose = ArPose({-3.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F, 1.0F}), .tracked = true};
        publisher.setBody(body);
        std::array<float, ArPublisher::kExpressions> expressions{};
        expressions[17] = 0.75F;
        publisher.setFace(body[5].pose, expressions);
    };
    // clang-format on

    const float half = std::numbers::pi_v<float> * 0.25F;
    scene.sight.viewer = ArPose({-1.0F, 0.0F, 0.0F}, {0.0F, std::sin(half), 0.0F, std::cos(half)});
    run();
    ASSERT_EQ(joints.size(), 22U);
    EXPECT_NEAR(joints[5].location.pose.position.z, -2.0F, kNear);
    EXPECT_FLOAT_EQ(joints[5].confidence, 1.0F);
    EXPECT_FALSE(joints[0].location.tracked);
    EXPECT_FLOAT_EQ(joints[0].confidence, 0.0F);
    EXPECT_NEAR(face.location.pose.position.z, -2.0F, kNear);
    EXPECT_FLOAT_EQ(face.upperConfidence, 1.0F);
    ASSERT_EQ(weights.size(), 52U);
    EXPECT_FLOAT_EQ(weights[17], 0.75F);

    present = false;
    step(2);
    EXPECT_EQ(std::ranges::count(tracking.calls, "removeBody"), 1);
    EXPECT_EQ(std::ranges::count(tracking.calls, "removeFace"), 1);
}

TEST_F(AugmentedRealityEngineTest, HandsOutTheObjectsOfTheSystemByName) {
    run();
    EXPECT_EQ(session.getNative("session"), 77U);
    EXPECT_NE(fail([&] { static_cast<void>(session.getNative("nothing")); }), "The call passed.");
}

} // namespace augmented_reality_plugin
