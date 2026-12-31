/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/ecs/component/Transform.h>
#include <api/image/Image.h>
#include <api/model/Model.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/renderer/Meter.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::lighting::LitScene;
using v3d::render::realtime::renderer::Grade;
using v3d::render::realtime::renderer::Meter;
using v3d::render::realtime::resource::MeshRegistry;

namespace {

const VkFormat floatFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t size = 32;

/** The light of the scene when it is dim and when it is bright, 5 stops either side of white. **/
const float dim = 1.0F / 32.0F;
const float bright = 32.0F;

using Picture = boost::shared_ptr<v3d::image::Image>;

/** What one frame is drawn with. **/
struct Shown final {
    float light = 1.0F;     /**< the light on the surfaces, where 1 shows their own colours **/
    float exposure = 0.0F;  /**< the shot's, in stops **/
    std::optional<Meter::Follow> follow{};
};

/**
 * Two flat surfaces that fill the view, one as bright as the light and one a quarter of it. Their
 * average brightness is a stop below the light. Declare it after the Headless it draws with.
 **/
class Stage final {
 public:
    Stage(v3d::test::Headless* headless, VkFormat colour, VkFormat output) :
        headless_(headless),
        meshes_(headless->logger, headless->context, boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger)),
        output_(boost::make_shared<RenderTarget>(*headless->context, RenderTarget::Spec{.width = size, .height = size, .colour = output})),
        scene_(*headless->context, LitScene::Spec{.width = size, .height = size, .colour = colour, .output = output, .shadowTexels = 0}) {
        add("bright", {.left = -1.0F, .grey = 1.0F});
        add("quarter", {.left = 0.0F, .grey = 0.25F});
    }

    /** Draw a frame, and read the graded picture back. **/
    Picture draw(const Shown& shown, const std::string& path = "data_out/lit_follow.png") {
        LitScene::Shot shot{.exposure = shown.exposure, .follow = shown.follow};
        // one band, so the light and the base colours alone decide what is drawn
        shot.settings.bands = glm::vec3(1.0F);
        shot.settings.colour = glm::vec3(shown.light);
        shot.settings.shadowColour = glm::vec3(shown.light);
        shot.settings.outline = 0.0F;
        const boost::shared_ptr<Pass> into = frame_.pass("grade");
        into->target(output_);
        scene_.draw(&frame_, into.get(), registry_, meshes_, shot);
        const Picture picture = headless_->picture(frame_, *output_, path);
        frame_.reset();
        BOOST_REQUIRE(picture);
        return picture;
    }

    const Frame& frame() const noexcept {
        return frame_;
    }

    LitScene& scene() noexcept {
        return scene_;
    }

 private:
    /** One surface: where it starts across the view, in clip space, and its colour. **/
    struct Surface final {
        float left;
        float grey;
    };

    /** Add a surface that covers half the view and faces the viewer. **/
    void add(const std::string& name, const Surface& surface) {
        const float left = surface.left;
        v3d::model::Model model;
        // clockwise as seen, from the top left. Clip space has y down
        const std::array<glm::vec3, 4> corners = { glm::vec3(left, -1.0F, 0.5F), glm::vec3(left + 1.0F, -1.0F, 0.5F),
            glm::vec3(left + 1.0F, 1.0F, 0.5F), glm::vec3(left, 1.0F, 0.5F) };
        for (const glm::vec3& corner : corners) {
            v3d::model::Model::Vertex vertex;
            vertex.position = corner;
            vertex.normal = glm::vec3(0.0F, 0.0F, -1.0F);
            model.vertices().push_back(vertex);
        }
        model.indices() = { 0, 1, 2, 0, 2, 3 };
        v3d::model::Model::Material material;
        material.baseColour = glm::vec4(glm::vec3(surface.grey), 1.0F);
        model.materials().push_back(material);
        model.parts().push_back({0, 6, 0});
        const entt::entity entity = registry_.create();
        registry_.emplace<v3d::ecs::component::Transform>(entity);
        registry_.emplace<v3d::render::realtime::component::Mesh>(entity,
            v3d::render::realtime::component::Mesh{meshes_.add(name, model), false});
    }

    v3d::test::Headless* headless_;
    MeshRegistry meshes_;
    entt::registry registry_;
    boost::shared_ptr<RenderTarget> output_;
    LitScene scene_;
    Frame frame_;
};

/** The exposure the stage asks for in a light, worked out by hand. **/
float goal(float light) {
    return std::log2(0.18F) - (std::log2(light) - 1.0F);
}

/** The largest difference in any byte between two pictures of one size. **/
int largest(const Picture& one, const Picture& other) {
    BOOST_REQUIRE(one->size() == other->size());
    int most = 0;
    for (std::size_t at = 0; at < one->size(); at++) {
        most = std::max(most, std::abs(static_cast<int>(one->data()[at]) - static_cast<int>(other->data()[at])));
    }
    return most;
}

/** The names of a frame's passes that measure the scene or move its exposure. **/
std::vector<std::string> following(const Frame& frame) {
    std::vector<std::string> names;
    for (const boost::shared_ptr<Pass>& pass : frame.passes()) {
        if (pass->name() != "lit" && pass->name() != "grade") {
            names.push_back(pass->name());
        }
    }
    return names;
}

BOOST_AUTO_TEST_SUITE(lit_follow_test)

/**
 * A followed scene matches one shown at the exposure worked out by hand, for either kind of
 * output. It does in its first frame, and again once it has settled after a step from dim to
 * bright. In between, it is brighter.
 **/
BOOST_AUTO_TEST_CASE(a_followed_scene_settles_at_the_exposure_worked_out_by_hand) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    for (const VkFormat output : { VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB }) {
        Stage fixed(&headless, floatFormat, output);
        Stage followed(&headless, floatFormat, output);
        const Meter::Follow follow{.elapsed = 1.0F / 30.0F};
        // drawn first, because a frame that leaves the followed scene out starts it again
        const Picture dimly = fixed.draw({.light = dim, .exposure = goal(dim)}, "data_out/lit_follow_dim.png");
        const Picture brightly = fixed.draw({.light = bright, .exposure = goal(bright)}, "data_out/lit_follow_bright.png");
        BOOST_TEST(largest(followed.draw({.light = dim, .follow = follow}), dimly) <= 1);

        const Picture stepped = followed.draw({.light = bright, .follow = follow}, "data_out/lit_follow_stepped.png");
        BOOST_TEST(largest(stepped, brightly) > 50);
        Picture settled;
        for (int frame = 0; frame < 5 * 30; frame++) {
            settled = followed.draw({.light = bright, .follow = follow}, "data_out/lit_follow_settled.png");
        }
        BOOST_TEST(largest(settled, brightly) <= 1);
        // both settle at one average brightness, so the two pictures match too
        BOOST_TEST(largest(settled, dimly) <= 1);
    }
    BOOST_TEST(headless.silent());
}

/**
 * The shot's exposure is added to the one a followed scene asks for.
 **/
BOOST_AUTO_TEST_CASE(a_followed_scene_adds_the_shots_exposure) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    Stage fixed(&headless, floatFormat, VK_FORMAT_R8G8B8A8_UNORM);
    Stage followed(&headless, floatFormat, VK_FORMAT_R8G8B8A8_UNORM);
    const Picture expected = fixed.draw({.light = bright, .exposure = goal(bright) + 1.5F});
    const Picture drawn = followed.draw({.light = bright, .exposure = 1.5F, .follow = Meter::Follow{.elapsed = 0.0F}});
    BOOST_TEST(largest(drawn, expected) <= 1);
    BOOST_TEST(headless.silent());
}

/**
 * A scene at a fixed exposure makes no pass and no texture for one that follows. A scene that
 * stops following drops the passes, and is drawn as one that never followed. When it follows again
 * it starts at its goal.
 **/
BOOST_AUTO_TEST_CASE(a_fixed_exposure_makes_none_of_the_passes) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    Stage stage(&headless, floatFormat, VK_FORMAT_R8G8B8A8_UNORM);
    const Meter::Follow follow{.elapsed = 0.1F};
    const std::size_t textures = headless.context->resources()->textureCount();
    const Picture before = stage.draw({.light = bright, .exposure = -3.0F});
    BOOST_TEST(following(stage.frame()).empty());
    BOOST_TEST(headless.context->resources()->textureCount() == textures);

    const Picture started = stage.draw({.light = bright, .follow = follow});
    const std::vector<std::string> names = { "lit meter 0", "lit meter 1", "lit meter 2", "lit exposure" };
    BOOST_TEST(following(stage.frame()) == names, boost::test_tools::per_element());
    BOOST_TEST(headless.context->resources()->textureCount() > textures);
    stage.draw({.light = dim, .follow = follow});

    const Picture after = stage.draw({.light = bright, .exposure = -3.0F});
    BOOST_TEST(following(stage.frame()).empty());
    BOOST_TEST(largest(after, before) == 0);
    BOOST_TEST(largest(stage.draw({.light = bright, .follow = follow}), started) == 0);
    BOOST_TEST(headless.silent());
}

/**
 * A scene in an sRGB target has no exposure to move, so a shot that follows it makes no pass and
 * draws the same picture.
 **/
BOOST_AUTO_TEST_CASE(an_srgb_scene_is_not_followed) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    Stage stage(&headless, VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R8G8B8A8_UNORM);
    const Picture plain = stage.draw({.light = 0.5F});
    const Picture followed = stage.draw({.light = 0.5F, .follow = Meter::Follow{.elapsed = 0.1F}});
    BOOST_TEST(following(stage.frame()).empty());
    BOOST_TEST(largest(followed, plain) == 0);
    BOOST_TEST(headless.silent());
}

/**
 * Two runs of the same frames give the same bytes in every frame, and so does a run whose scene
 * is resized on the way and back.
 **/
BOOST_AUTO_TEST_CASE(a_followed_scene_draws_the_same_bytes_again) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    const auto run = [&headless](bool resizes) {
        Stage stage(&headless, floatFormat, VK_FORMAT_R8G8B8A8_UNORM);
        const Meter::Follow follow{.elapsed = 1.0F / 60.0F};
        std::vector<Picture> pictures = { stage.draw({.light = dim, .follow = follow}) };
        for (int frame = 0; frame < 12; frame++) {
            if (resizes && frame == 6) {
                stage.scene().resize(size * 5, size * 3);
                stage.scene().resize(size, size);
            }
            pictures.push_back(stage.draw({.light = bright, .follow = follow}));
        }
        return pictures;
    };
    const std::vector<Picture> first = run(false);
    const std::vector<Picture> second = run(false);
    const std::vector<Picture> resized = run(true);
    for (std::size_t frame = 0; frame < first.size(); frame++) {
        BOOST_TEST(largest(first[frame], second[frame]) == 0);
        BOOST_TEST(largest(first[frame], resized[frame]) == 0);
    }
    BOOST_TEST(largest(first.front(), first.back()) > 10);
    BOOST_TEST(headless.silent());
}

/**
 * The grade takes its exposure from a target only for a float scene, and a followed source keeps
 * its handle when the table is replaced: an inverting table inverts the picture.
 **/
BOOST_AUTO_TEST_CASE(a_followed_source_is_graded_by_a_replaced_table) {
    v3d::test::Headless headless(VK_FORMAT_R8G8B8A8_UNORM, size, size);
    Stage stage(&headless, floatFormat, VK_FORMAT_R8G8B8A8_UNORM);
    const Meter::Follow follow{.elapsed = 0.0F};
    const Picture plain = stage.draw({.light = bright, .follow = follow});
    std::vector<uint8_t> inverting = Grade::identity();
    for (std::size_t at = 0; at < inverting.size(); at++) {
        if (at % 4 != 3) {
            inverting[at] = static_cast<uint8_t>(255 - inverting[at]);
        }
    }
    BOOST_TEST(stage.scene().grade().replace(inverting));
    const Picture inverted = stage.draw({.light = bright, .follow = follow});
    const int shown = plain->data()[0];
    const int graded = inverted->data()[0];
    BOOST_TEST(std::abs(255 - shown - graded) <= 1);

    const RenderTarget encoded(*headless.context, RenderTarget::Spec{.width = size, .height = size, .colour = VK_FORMAT_R8G8B8A8_SRGB});
    BOOST_CHECK_THROW(stage.scene().grade().source(encoded, stage.scene().target(), 0), std::runtime_error);
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
