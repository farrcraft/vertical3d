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
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::lighting::LitScene;
using v3d::render::realtime::resource::MeshRegistry;

namespace {

const VkFormat outputFormat = VK_FORMAT_R8G8B8A8_UNORM;
const VkFormat floatFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t width = 128;
const uint32_t height = 64;

/** The greys in the surfaces' texture, as sRGB. They are 0.05, 0.22, 0.53 and 1 as light. **/
constexpr std::array<uint8_t, 4> tones = { 64, 128, 192, 255 };

/**
 * What the bright surface's texture is multiplied by, which puts its darkest tone at 1.6 times
 * white. The dim surface's is one over this, so its brightest tone is a 32nd of white.
 **/
const float brightness = 32.0F;

/** The stops that scale light by the brightness. **/
const float stops = 5.0F;

/** The tones of a surface as a picture shows them, from the darkest to the brightest. **/
using Shown = std::array<int, tones.size()>;

/**
 * A surface far brighter than white on the left and a dim one on the right, with the same tones
 * in the texture of each. Declare it after the Headless it draws with.
 **/
struct Surfaces final {
    explicit Surfaces(v3d::test::Headless* device) :
        headless(device),
        meshes(device->logger, device->context, boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, device->logger)),
        output(boost::make_shared<RenderTarget>(*device->context,
            RenderTarget::Spec{.width = width, .height = height, .colour = outputFormat})) {
        add("bright", surface(-1.0F, 0.0F, brightness));
        add("dim", surface(0.0F, 1.0F, 1.0F / brightness));
    }

    /** Draw the scene at an exposure and read the picture back. **/
    boost::shared_ptr<v3d::image::Image> draw(LitScene* scene, float exposure, const std::string& path) {
        LitScene::Shot shot{.exposure = exposure};
        // one band, so the texture and the base colour alone decide the light
        shot.settings.bands = glm::vec3(1.0F);
        shot.settings.outline = 0.0F;
        Frame frame;
        const boost::shared_ptr<Pass> into = frame.pass("grade");
        into->target(output);
        scene->draw(&frame, into.get(), registry, meshes, shot);
        return headless->picture(frame, *output, path);
    }

    v3d::test::Headless* headless;
    MeshRegistry meshes;
    entt::registry registry;
    boost::shared_ptr<RenderTarget> output;

 private:
    /**
     * A texture of the tones side by side. Each is 16 texels wide, so filtering leaves its middle
     * alone.
     **/
    static boost::shared_ptr<v3d::image::Image> toned() {
        const uint32_t block = 16;
        const boost::shared_ptr<v3d::image::Image> texture = boost::make_shared<v3d::image::Image>(
            glm::uvec2(block * tones.size(), block), static_cast<uint8_t>(32));
        for (std::size_t texel = 0; texel < static_cast<std::size_t>(texture->width()) * texture->height(); texel++) {
            const uint8_t tone = tones[(texel % texture->width()) / block];
            unsigned char* at = texture->data() + (texel * 4);
            at[0] = tone;
            at[1] = tone;
            at[2] = tone;
            at[3] = 255;
        }
        return texture;
    }

    /**
     * A flat surface over the full height of the view, given in clip space, facing the viewer.
     *
     * @param left where it starts across the view, from -1 to 1
     * @param right where it ends
     * @param light what its texture is multiplied by
     **/
    static v3d::model::Model surface(float left, float right, float light) {
        v3d::model::Model model;
        // clockwise as seen, from the top left. Clip space has y down
        const std::array<glm::vec2, 4> corners = { glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F, 1.0F), glm::vec2(0.0F, 1.0F) };
        for (const glm::vec2& corner : corners) {
            v3d::model::Model::Vertex vertex;
            vertex.position = glm::vec3(left + ((right - left) * corner.x), (corner.y * 2.0F) - 1.0F, 0.5F);
            vertex.normal = glm::vec3(0.0F, 0.0F, -1.0F);
            vertex.uv = corner;
            model.vertices().push_back(vertex);
        }
        model.indices() = { 0, 1, 2, 0, 2, 3 };
        v3d::model::Model::Material material;
        material.baseColour = glm::vec4(light, light, light, 1.0F);
        model.materials().push_back(material);
        model.parts().push_back({0, 6, 0});
        return model;
    }

    void add(const std::string& name, const v3d::model::Model& model) {
        const entt::entity entity = registry.create();
        registry.emplace<v3d::ecs::component::Transform>(entity);
        registry.emplace<v3d::render::realtime::component::Mesh>(entity,
            v3d::render::realtime::component::Mesh{meshes.add(name, model, { toned() }), false});
    }
};

/** The smallest step from one tone to the next. **/
int separation(const Shown& shown) {
    int least = 255;
    for (std::size_t tone = 1; tone < shown.size(); tone++) {
        least = std::min(least, shown[tone] - shown[tone - 1]);
    }
    return least;
}

/** The spec of a scene the size of the output. **/
LitScene::Spec sized(VkFormat colour) {
    return LitScene::Spec{.width = width, .height = height, .colour = colour, .output = outputFormat, .shadowTexels = 0};
}

/** The green of each tone of a surface, at the middle of the tone. **/
Shown read(const v3d::image::Image& picture, uint32_t left) {
    Shown shown = {};
    const std::size_t wide = width / 2 / tones.size();
    for (std::size_t tone = 0; tone < shown.size(); tone++) {
        const std::size_t texel = (static_cast<std::size_t>(height / 2) * width) + left + (tone * wide) + (wide / 2);
        shown[tone] = picture.data()[(texel * (picture.bpp() / 8)) + 1];
    }
    return shown;
}

Shown bright(const v3d::image::Image& picture) {
    return read(picture, 0);
}

Shown dim(const v3d::image::Image& picture) {
    return read(picture, width / 2);
}

BOOST_AUTO_TEST_SUITE(lit_float_test)

/**
 * A float scene keeps the detail of a surface many times brighter than white. Lowering the
 * exposure separates its tones, and raising it separates those of a dim surface beside it. The
 * two surfaces are 10 stops apart, so each at 5 stops towards the other shows the same tones.
 **/
BOOST_AUTO_TEST_CASE(an_exposure_brings_out_the_bright_or_the_dim_surface) {
    v3d::test::Headless headless(outputFormat, width, height);
    Surfaces surfaces(&headless);
    LitScene scene(*headless.context, sized(floatFormat));
    BOOST_TEST(scene.target().format() == floatFormat);

    const auto level = surfaces.draw(&scene, 0.0F, "data_out/lit_float_level.png");
    const auto lowered = surfaces.draw(&scene, -stops, "data_out/lit_float_lowered.png");
    const auto raised = surfaces.draw(&scene, stops, "data_out/lit_float_raised.png");
    BOOST_TEST_REQUIRE((level && lowered && raised));

    BOOST_TEST_MESSAGE("bright " << separation(bright(*lowered)) << " lowered, " << separation(bright(*level)) << " level, "
        << separation(bright(*raised)) << " raised");
    BOOST_TEST_MESSAGE("dim " << separation(dim(*lowered)) << " lowered, " << separation(dim(*level)) << " level, "
        << separation(dim(*raised)) << " raised");
    BOOST_TEST(separation(bright(*lowered)) >= 30);
    BOOST_TEST(separation(bright(*level)) < 10);
    BOOST_TEST(separation(dim(*raised)) >= 30);
    BOOST_TEST(separation(dim(*level)) < 10);
    BOOST_TEST(bright(*lowered) == dim(*raised), boost::test_tools::per_element());
    BOOST_TEST(headless.silent());
}

/**
 * An sRGB scene loses the light above white, so every tone of the bright surface is white, and
 * its picture is the same at any exposure.
 **/
BOOST_AUTO_TEST_CASE(an_srgb_scene_shows_the_bright_surface_as_one_value) {
    v3d::test::Headless headless(outputFormat, width, height);
    Surfaces surfaces(&headless);
    LitScene scene(*headless.context, sized(VK_FORMAT_R8G8B8A8_SRGB));

    const auto level = surfaces.draw(&scene, 0.0F, "data_out/lit_srgb_level.png");
    const auto lowered = surfaces.draw(&scene, -stops, "data_out/lit_srgb_lowered.png");
    BOOST_TEST_REQUIRE((level && lowered));
    const Shown white = { 255, 255, 255, 255 };
    BOOST_TEST(bright(*level) == white, boost::test_tools::per_element());
    BOOST_TEST(separation(dim(*level)) > 0);
    BOOST_TEST(std::equal(level->data(), level->data() + level->size(), lowered->data(), lowered->data() + lowered->size()));
    BOOST_TEST(headless.silent());
}

/**
 * A resized float scene is graded from a float target of the new size, at the shot's exposure.
 **/
BOOST_AUTO_TEST_CASE(a_resized_float_scene_keeps_its_light_and_its_exposure) {
    v3d::test::Headless headless(outputFormat, width, height);
    Surfaces surfaces(&headless);
    LitScene whole(*headless.context, sized(floatFormat));
    LitScene::Spec half = sized(floatFormat);
    half.width = width / 2;
    half.height = height / 2;
    LitScene resized(*headless.context, half);
    resized.resize(width, height);
    BOOST_TEST(resized.target().format() == floatFormat);

    const auto expected = surfaces.draw(&whole, -stops, "data_out/lit_float_whole.png");
    const auto drawn = surfaces.draw(&resized, -stops, "data_out/lit_float_resized.png");
    BOOST_TEST_REQUIRE((expected && drawn));
    BOOST_TEST(std::equal(expected->data(), expected->data() + expected->size(), drawn->data(), drawn->data() + drawn->size()));
    BOOST_TEST(headless.silent());
}

/**
 * A lit scene in a format that is neither sRGB nor the half float one is refused, and the reason
 * names the scene.
 **/
BOOST_AUTO_TEST_CASE(a_lit_scene_in_another_format_is_refused) {
    const v3d::test::Headless headless(outputFormat, width, height);
    const auto named = [](const std::runtime_error& error) { return std::string(error.what()).find("The lit scene lit ") != std::string::npos; };
    for (const VkFormat format : { VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_UNDEFINED }) {
        BOOST_CHECK_EXCEPTION(LitScene(*headless.context, sized(format)), std::runtime_error, named);
    }
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
