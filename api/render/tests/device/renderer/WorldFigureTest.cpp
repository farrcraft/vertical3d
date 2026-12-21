/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/asset/media/kind/Rig.h>
#include <api/image/Image.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/canvas/DepthOrder.h>
#include <api/render/realtime/canvas/Figure.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace canvas = v3d::render::realtime::canvas;
namespace rig = v3d::animation::rig;
using v3d::render::realtime::resource::TextureHandle;

const VkFormat kColourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t kSize = 16;

// how many pixels a unit of a figure's space covers, so that each check lies several pixels
// inside the parts it looks at
const float kScale = 400.0F;

// how far a channel may be from the value worked out by hand, for the rounding of a texel
// sampled between two of the same colour and of a blend
const int kTolerance = 3;

// a body, a head and two two-bone arms, with a sleeve weighted across the elbow and a hand of two
// attachments, made by api/asset/tests/generators/make_rig_fixtures.py in Blender
const char* const FIGURE = "rigs/figure.glb";

// every blend mode, a dark colour, a deform target and a clipping polygon - the same script
const char* const EFFECTS = "rigs/effects.glb";

// the colour of the quad drawn behind every figure
constexpr glm::ivec4 kBlue(0, 0, 255, 255);

/**
 * A rig file, its first figure and the textures of that figure's images.
 **/
struct Loaded {
    boost::shared_ptr<v3d::asset::media::kind::Rig> asset;
    std::vector<TextureHandle> textures;

    const rig::Rig& figure() const {
        return *asset->figures()[0].rig;
    }

    const rig::Clip& clip() const {
        return asset->figures()[0].clips.at(0);
    }
};

/**
 * A projection measuring the world in pixels of the target.
 **/
glm::mat4 pixels() {
    glm::mat4 projection(1.0F);
    projection[0][0] = 2.0F / static_cast<float>(kSize);
    projection[1][1] = 2.0F / static_cast<float>(kSize);
    projection[3][0] = -1.0F;
    projection[3][1] = -1.0F;
    return projection;
}

/**
 * Read a rig and upload each texture its images name once, so images of one sheet share it.
 **/
Loaded load(v3d::test::Headless* headless, const char* name) {
    v3d::asset::Manager assets(V3D_ASSET_FIXTURES, headless->logger);
    v3d::asset::media::registerLoaders(assets, headless->logger);
    auto read = assets.load<v3d::asset::media::kind::Rig>(name);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));

    Loaded loaded{ .asset = *read, .textures = {} };
    std::map<std::string, TextureHandle> uploaded;
    for (const rig::Image& image : loaded.figure().images) {
        if (!uploaded.contains(image.texture)) {
            const boost::shared_ptr<v3d::image::Image> pixels = loaded.asset->texture(image.texture);
            BOOST_REQUIRE(pixels);
            uploaded[image.texture] = headless->context->textures()->texture(pixels).value();
        }
        loaded.textures.push_back(uploaded[image.texture]);
    }
    return loaded;
}

/**
 * @return the parts a figure shows at a time of its clip, in its default skin
 **/
std::vector<rig::Part> posed(const Loaded& loaded, float time) {
    rig::Pose pose = rig::rest(loaded.figure());
    rig::sample(loaded.figure(), loaded.clip(), time, &pose);
    std::vector<rig::Part> parts;
    rig::parts(loaded.figure(), pose, 0, &parts);
    return parts;
}

/**
 * @return the parts but those of the slots named, keeping every clip's start and end
 **/
std::vector<rig::Part> without(const Loaded& loaded, const std::vector<rig::Part>& parts, const std::set<std::string>& slots) {
    std::vector<rig::Part> kept;
    for (const rig::Part& part : parts) {
        const bool drawn = part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh;
        if (!drawn || !slots.contains(loaded.figure().slots[part.slot].name)) {
            kept.push_back(part);
        }
    }
    return kept;
}

/**
 * @return a copy of the part a slot shows, since GCC takes a reference returned beside a
 * temporary name for one that may dangle
 **/
rig::Part shownBy(const Loaded& loaded, const std::vector<rig::Part>& parts, const std::string& slot) {
    const auto found = std::find_if(parts.begin(), parts.end(), [&](const rig::Part& part) {
        return part.kind != rig::Part::Kind::ClipStart && part.kind != rig::Part::Kind::ClipEnd && loaded.figure().slots[part.slot].name == slot;
    });
    BOOST_REQUIRE(found != parts.end());
    return *found;
}

/**
 * @return a point of a region, at fractions of the way across it and up it
 **/
glm::vec2 within(const rig::Part& region, float across, float up) {
    BOOST_REQUIRE(region.positions.size() == 4);
    const glm::vec2 bottom = region.positions[0] + (across * (region.positions[1] - region.positions[0]));
    const glm::vec2 top = region.positions[3] + (across * (region.positions[2] - region.positions[3]));
    return bottom + (up * (top - bottom));
}

/**
 * @return the middle of the last triangle of a mesh
 **/
glm::vec2 lastTriangle(const rig::Part& mesh) {
    BOOST_REQUIRE(mesh.indices.size() >= 3);
    const std::size_t first = mesh.indices.size() - 3;
    return (mesh.positions[mesh.indices[first]] + mesh.positions[mesh.indices[first + 1]] + mesh.positions[mesh.indices[first + 2]]) / 3.0F;
}

/**
 * @return the texel in the middle of one of a rig's images
 **/
glm::ivec4 texel(const Loaded& loaded, std::uint32_t image) {
    const rig::Image& placed = loaded.figure().images.at(image);
    const boost::shared_ptr<v3d::image::Image> pixels = loaded.asset->texture(placed.texture);
    const glm::vec2 middle = (placed.min + placed.max) * 0.5F;
    const auto x = static_cast<std::size_t>(middle.x * static_cast<float>(pixels->width()));
    const auto y = static_cast<std::size_t>(middle.y * static_cast<float>(pixels->height()));
    const std::size_t channels = pixels->bpp() / 8U;
    const unsigned char* at = pixels->data() + (((y * pixels->width()) + x) * channels);
    return glm::ivec4(at[0], at[1], at[2], channels == 4 ? at[3] : 255);
}

/**
 * Draw a figure's parts as one group in a depth order, nearer than a blue quad behind it that
 * fills the target, magnified about one point of the figure.
 *
 * @return the pixel that point lands on
 **/
glm::ivec4 seen(v3d::test::Headless* headless, const Loaded& loaded, const std::vector<rig::Part>& parts, glm::vec2 point) {
    const float middle = static_cast<float>(kSize) / 2.0F;
    const glm::mat4 place = glm::translate(glm::mat4(1.0F), glm::vec3(middle + 0.5F, middle + 0.5F, 0.5F)) *
        glm::scale(glm::mat4(1.0F), glm::vec3(kScale, kScale, 1.0F)) * glm::translate(glm::mat4(1.0F), glm::vec3(-point, 0.0F));
    const auto size = static_cast<float>(kSize);
    const canvas::World::Corners whole{ glm::vec3(0.0F, 0.0F, 0.5F), glm::vec3(size, 0.0F, 0.5F), glm::vec3(size, size, 0.5F),
        glm::vec3(0.0F, size, 0.5F) };

    canvas::DepthOrder order;
    canvas::Figure figure;
    figure.draw(1.0F, parts, loaded.textures, place, &order);
    order.quad(2.0F, whole, glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    canvas::World world;
    order.into(&world);

    const boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> target = boost::make_shared<v3d::render::realtime::frame::RenderTarget>(*headless->context,
        v3d::render::realtime::frame::RenderTarget::Spec{ .width = kSize, .height = kSize, .colour = kColourFormat });
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("world");
    pass->target(target);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    pass->camera(glm::mat4(1.0F), pixels());
    headless->context->worldQuads()->submit(world, pass.get());
    const boost::shared_ptr<v3d::image::Image> picture = headless->picture(frame, *target, "data_out/world_figure.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless->silent());
    const unsigned char* at = picture->data() + (((static_cast<std::size_t>(kSize / 2) * kSize) + (kSize / 2)) * 4);
    return glm::ivec4(at[0], at[1], at[2], at[3]);
}

bool alike(const glm::ivec4& one, const glm::ivec4& two) {
    for (int channel = 0; channel < 4; channel++) {
        if (std::abs(one[channel] - two[channel]) > kTolerance) {
            return false;
        }
    }
    return true;
}

/**
 * @return a colour multiplied by another, channel by channel, as bytes
 **/
glm::ivec4 times(const glm::ivec4& colour, const glm::vec4& by) {
    return glm::ivec4((glm::vec4(colour) * by) + glm::vec4(0.5F));
}

BOOST_AUTO_TEST_SUITE(world_figure_test)

/**
 * The figure's clip passes the far arm behind the body halfway through. Where the two overlap,
 * the far arm covers the body at the start and the body covers the far arm at the end.
 *
 * The overlap is a hundredth of a unit wide at the far arm's edge. There the arm's texture is
 * sampled at its last texel and mixed with the sheet around it, so the arm's colour is not known
 * exactly. At the start the pixel is held to be unlike the body, and at the end to be the body's
 * own texel under its tint.
 **/
BOOST_AUTO_TEST_CASE(the_far_arm_passes_behind_the_body) {
    v3d::test::Headless headless(kColourFormat, kSize, kSize);
    const Loaded loaded = load(&headless, FIGURE);
    const glm::vec2 overlap(-0.195F, 1.3F);

    const std::vector<rig::Part> start = posed(loaded, 0.0F);
    const glm::ivec4 body = texel(loaded, shownBy(loaded, start, "body").image);
    BOOST_TEST(!alike(seen(&headless, loaded, start, overlap), body));
    BOOST_TEST(alike(seen(&headless, loaded, without(loaded, start, { "farUpper" }), overlap), body));

    const std::vector<rig::Part> end = posed(loaded, 1.0F);
    BOOST_TEST(alike(seen(&headless, loaded, end, overlap), times(body, shownBy(loaded, end, "body").colour)));
}

/**
 * The clip keys the body's colour from white to a red tint, which multiplies its texture.
 **/
BOOST_AUTO_TEST_CASE(a_slot_is_tinted_by_its_keyed_colour) {
    v3d::test::Headless headless(kColourFormat, kSize, kSize);
    const Loaded loaded = load(&headless, FIGURE);
    const glm::vec2 middle(0.0F, 1.0F);

    const std::vector<rig::Part> start = posed(loaded, 0.0F);
    const glm::ivec4 body = texel(loaded, shownBy(loaded, start, "body").image);
    BOOST_TEST(alike(seen(&headless, loaded, start, middle), body));

    const std::vector<rig::Part> end = posed(loaded, 1.0F);
    const glm::vec4 tint = shownBy(loaded, end, "body").colour;
    BOOST_TEST_REQUIRE(tint.g < 0.9F);
    BOOST_TEST(alike(seen(&headless, loaded, end, middle), times(body, tint)));
}

/**
 * The sleeve is a mesh weighted across the elbow. Raised and bent at the end of the clip, its
 * last triangle is drawn where its joints have moved it, out over the background where nothing
 * stood at the start. The hand shows its other attachment.
 **/
BOOST_AUTO_TEST_CASE(the_sleeve_bends_and_the_hand_swaps) {
    v3d::test::Headless headless(kColourFormat, kSize, kSize);
    const Loaded loaded = load(&headless, FIGURE);

    const std::vector<rig::Part> start = posed(loaded, 0.0F);
    const std::vector<rig::Part> end = posed(loaded, 1.0F);
    const rig::Part sleeve = shownBy(loaded, end, "sleeve");
    BOOST_REQUIRE(sleeve.kind == rig::Part::Kind::Mesh);
    const glm::vec2 cuff = lastTriangle(sleeve);
    BOOST_TEST(alike(seen(&headless, loaded, end, cuff), texel(loaded, sleeve.image)));
    BOOST_TEST(alike(seen(&headless, loaded, start, cuff), kBlue));

    const rig::Part open = shownBy(loaded, start, "hand");
    const rig::Part closed = shownBy(loaded, end, "hand");
    BOOST_TEST_REQUIRE(open.image != closed.image);
    BOOST_TEST(alike(seen(&headless, loaded, start, within(open, 0.5F, 0.5F)), texel(loaded, open.image)));
    BOOST_TEST(alike(seen(&headless, loaded, end, within(closed, 0.5F, 0.5F)), texel(loaded, closed.image)));
}

/**
 * The effects rig's mask clips the slots after it, the multiply slot among them, to its polygon.
 * Inside the polygon the multiply part darkens what is beneath it by its texel. Just outside it,
 * the part is cut away and what is beneath is drawn as it would be without the part. The slots
 * after the multiply one are left out, so nothing is drawn over the two points. Both hold at the
 * start and at the end of the clip, which turns the joint the part and the mask stand on.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_clipped_to_its_mask) {
    v3d::test::Headless headless(kColourFormat, kSize, kSize);
    const Loaded loaded = load(&headless, EFFECTS);
    const std::set<std::string> after{ "glow", "light", "spark" };

    for (const float time : { 0.0F, 1.0F }) {
        const std::vector<rig::Part> parts = without(loaded, posed(loaded, time), after);
        const std::vector<rig::Part> beneath = without(loaded, parts, { "shade" });
        const rig::Part shade = shownBy(loaded, parts, "shade");
        const glm::vec4 multiplier = glm::vec4(texel(loaded, shade.image)) / 255.0F;
        BOOST_TEST_REQUIRE(multiplier.r < 0.9F);

        const glm::vec2 inside = within(shade, 0.25F, 0.5F);
        const glm::ivec4 under = seen(&headless, loaded, beneath, inside);
        BOOST_TEST(alike(seen(&headless, loaded, parts, inside), times(under, glm::vec4(glm::vec3(multiplier), 1.0F))), "at " << time);

        const glm::vec2 outside = within(shade, 0.95F, 0.5F);
        BOOST_TEST(alike(seen(&headless, loaded, parts, outside), seen(&headless, loaded, beneath, outside)), "at " << time);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
