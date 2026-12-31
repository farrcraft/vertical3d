/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/ecs/component/Transform.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/lighting/ShadowBounds.h>
#include <api/render/realtime/renderer/Meter.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/Timings.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lighting = v3d::render::realtime::lighting;

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::Recorder;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::lighting::LitScene;
using v3d::render::realtime::renderer::Meter;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::vulkan::frame::Timings;

namespace {

const VkFormat outputFormat = VK_FORMAT_R8G8B8A8_UNORM;
const VkFormat floatFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t width = 1920;
const uint32_t height = 1080;

/** How long a scene is measured for, and the most frames it is drawn in. **/
const std::chrono::seconds longest(2);
const std::size_t most = 600;

/** One pass and the median of its times, in milliseconds. **/
struct Cost final {
    std::string pass;
    double median = 0.0;
};

/**
 * A hundred cubes that cast shadows, in rows on a ground that fills the view, seen from above.
 * Declare it after the Headless it draws with.
 **/
class Field final {
 public:
    explicit Field(v3d::test::Headless* headless) :
        headless_(headless),
        meshes_(headless->logger, headless->context, boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger)),
        output_(boost::make_shared<RenderTarget>(*headless->context,
            RenderTarget::Spec{.width = width, .height = height, .colour = outputFormat})) {
        stand(meshes_.add("ground", v3d::test::cube(glm::vec4(0.55F, 0.6F, 0.5F, 1.0F))), glm::vec3(0.0F, -0.05F, 0.0F),
            glm::vec3(60.0F, 0.1F, 60.0F), false);
        const MeshHandle crate = meshes_.add("crate", v3d::test::cube(glm::vec4(0.8F, 0.3F, 0.2F, 1.0F)));
        const int side = 10;
        for (int row = 0; row < side; row++) {
            for (int column = 0; column < side; column++) {
                stand(crate, glm::vec3((static_cast<float>(column) * 2.0F) - 9.0F, 0.5F, (static_cast<float>(row) * 2.0F) - 9.0F),
                    glm::vec3(1.0F), true);
            }
        }
        v3d::type::camera::Isometric orbit;
        orbit.target(glm::vec3(0.0F));
        orbit.zoom(6.0F);
        camera_.profile().clipping(glm::vec2(0.1F, 100.0F));
        camera_.profile().pixelAspect(static_cast<float>(width) / static_cast<float>(height));
        orbit.apply(&camera_);
        camera_.createProjection();
        camera_.createView();
    }

    /**
     * Draw the field over and over, with no wait between frames, and time each pass.
     *
     * @param colour the format of the scene's target
     * @param follow how the exposure follows the scene, or nothing for a fixed one
     * @return each pass in the order it was recorded
     **/
    std::vector<Cost> measure(VkFormat colour, const std::optional<Meter::Follow>& follow) {
        LitScene scene(*headless_->context, LitScene::Spec{.width = width, .height = height, .colour = colour, .output = outputFormat});
        const std::optional<lighting::ShadowBounds> bounds = lighting::fitShadow(registry_, {}, {.margin = 3.0F, .meshes = &meshes_});
        BOOST_REQUIRE(bounds.has_value());
        Timings& timings = headless_->context->ring()->timings();
        Frame frame;
        std::vector<std::string> order;
        std::map<std::string, std::vector<double>> times;
        // a slot's times are read when it is begun again, so the first of them are another scene's
        const std::size_t behind = headless_->context->ring()->framesInFlight();
        const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
        for (std::size_t drawn = 0; drawn <= behind * 2 || (drawn < most && std::chrono::steady_clock::now() - start < longest); drawn++) {
            LitScene::Shot shot{.view = camera_.view(), .projection = camera_.projection(), .follow = follow};
            shot.shadows = lighting::shadowLight(shot.settings.light, *bounds);
            const boost::shared_ptr<Pass> into = frame.pass("grade");
            into->target(output_);
            scene.draw(&frame, into.get(), registry_, meshes_, shot);
            VkCommandBuffer commands = headless_->context->ring()->begin();
            if (drawn >= behind) {
                order.clear();
                for (const Timings::Timing& span : timings.last()) {
                    order.push_back(span.name);
                    times[span.name].push_back(span.milliseconds);
                }
            }
            Recorder::record(commands, frame, Recorder::Target(), *headless_->context->resources(),
                headless_->context->frameUniforms().get(), &timings);
            headless_->submit(commands);
            frame.reset();
        }
        headless_->context->ring()->waitIdle();
        std::vector<Cost> costs;
        for (const std::string& pass : order) {
            std::vector<double>& each = times[pass];
            std::sort(each.begin(), each.end());
            costs.push_back({pass, each[each.size() / 2]});
        }
        return costs;
    }

 private:
    void stand(const MeshHandle& mesh, const glm::vec3& position, const glm::vec3& scale, bool castsShadow) {
        const entt::entity entity = registry_.create();
        v3d::ecs::component::Transform transform;
        transform.position = position;
        transform.scale = scale;
        registry_.emplace<v3d::ecs::component::Transform>(entity, transform);
        registry_.emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{mesh, castsShadow});
    }

    v3d::test::Headless* headless_;
    MeshRegistry meshes_;
    entt::registry registry_;
    boost::shared_ptr<RenderTarget> output_;
    v3d::type::camera::Camera camera_;
};

/** Print what a scene cost, and check that every time is a real one. **/
void report(const std::string& scene, const std::vector<Cost>& costs) {
    double total = 0.0;
    for (const Cost& cost : costs) {
        BOOST_TEST_MESSAGE(scene << ": " << cost.pass << " " << cost.median << " ms");
        BOOST_TEST((std::isfinite(cost.median) && cost.median >= 0.0));
        total += cost.median;
    }
    BOOST_TEST_MESSAGE(scene << ": total " << total << " ms");
}

/**
 * What a lit scene costs at 1920 by 1080 in an sRGB target, in a float one, and in a float one
 * whose exposure follows it. The times are printed, for --log_level=message to show, and are not
 * held to a limit. A float scene draws the passes an sRGB one does, and following it adds the
 * passes that measure it.
 *
 * Covers the base: f34d027eb brought the last of these passes. Checked by making LitScene::draw()
 * ignore the shot's follow, which fails the count of the measuring passes.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_is_timed_in_each_kind_of_target) {
    v3d::test::Headless headless(outputFormat, width, height);
    if (!headless.context->ring()->timings().enabled()) {
        BOOST_TEST_MESSAGE("the graphics queue writes no timestamps, so there is nothing to time");
        return;
    }
    const v3d::render::realtime::vulkan::device::Device::Description& device = headless.device->description();
    BOOST_TEST_MESSAGE(device.name << ", driver " << VK_API_VERSION_MAJOR(device.driver) << "." << VK_API_VERSION_MINOR(device.driver) << "."
        << VK_API_VERSION_PATCH(device.driver));

    Field field(&headless);
    const std::vector<Cost> encoded = field.measure(VK_FORMAT_R8G8B8A8_SRGB, std::nullopt);
    const std::vector<Cost> floating = field.measure(floatFormat, std::nullopt);
    const std::vector<Cost> following = field.measure(floatFormat, Meter::Follow{.elapsed = 1.0F / 60.0F});
    report("sRGB", encoded);
    report("float", floating);
    report("float, followed", following);

    // the shadow map, the scene and the grade
    BOOST_TEST(encoded.size() == 3U);
    BOOST_TEST(floating.size() == 3U);
    // six passes average the scene down to one texel, and one moves the exposure
    BOOST_TEST(following.size() == 10U);
    BOOST_TEST(headless.silent());
}

};  // namespace
