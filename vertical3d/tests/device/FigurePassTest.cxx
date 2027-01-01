/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Image.h>
#include <api/animation/rig/Part.h>
#include <api/brep/Primitives.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/render/realtime/canvas/Figure.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Line.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Pass.h>
#include <vertical3d/src/view/ShadedPass.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/CutOut.h>
#include <vertical3d/tests/support/figure/Fan.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::editor::test::CutOut;
using v3d::editor::test::half;
using v3d::editor::test::plain;
using v3d::render::realtime::frame::Pass;

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t size = 64;

constexpr glm::u8vec4 RED(220U, 40U, 30U, 255U);
constexpr glm::u8vec4 GREEN(30U, 180U, 60U, 160U);
constexpr glm::u8vec4 GREY(128U, 128U, 128U, 255U);

/** The colours of the weights 0 and 1. **/
constexpr glm::vec3 NONE(0.10F, 0.15F, 0.85F);
constexpr glm::vec3 WHOLE(0.90F, 0.10F, 0.08F);

/**
 * What one submit adds to a pass.
 **/
using Submit = std::function<void(const v3d::type::camera::Camera& camera, Pass* pass)>;

/**
 * A figure whose slot called sleeve is a mesh of two blocks, the lower wholly on the root and the
 * upper wholly on a joint called arm. Its image is red on the left and grey on the right.
 **/
struct Sleeved : CutOut {
    explicit Sleeved(const std::string& name) :
        CutOut(name),
        held(boost::shared_ptr<void>(), &scene),
        arm(joint("arm", root)),
        sleeve({ .scene = held, .figure = figure, .slot = "sleeve", .region = "sleeve" }) {
        namespace command = v3d::editor::command::figure;
        image("sleeve.png", [](const glm::uvec2& pixel) { return pixel.x < 4U ? RED : GREY; });
        slot("sleeve", *root, "sleeve.png", { .size = glm::vec2(0.6F, 1.8F) });
        done(command::makeMesh(sleeve, { .points = { { -0.3F, -0.9F }, { 0.3F, -0.9F }, { -0.3F, -0.1F }, { 0.3F, -0.1F }, { -0.3F, 0.1F }, { 0.3F, 0.1F },
            { -0.3F, 0.9F }, { 0.3F, 0.9F } }, .triangles = { 0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4, 4, 5, 7, 4, 7, 6 } }));
        done(command::bindRegion(sleeve, { root, arm }));
        done(command::weighRegion(sleeve, { .points = { 0, 1, 2, 3 }, .joint = root, .weight = 1.0F }));
        done(command::weighRegion(sleeve, { .points = { 4, 5, 6, 7 }, .joint = arm, .weight = 1.0F }));
    }

    static void done(const v3d::editor::command::figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    boost::shared_ptr<v3d::editor::scene::Scene> held;  /**< the case's scene, which outlives the commands **/
    boost::shared_ptr<flat::Joint> arm;
    v3d::editor::command::figure::Change::Subject sleeve;
};

/**
 * A view of the origin from z of 5, a little to one side, as the editor's views are made.
 **/
v3d::type::camera::Camera camera(bool orthographic) {
    v3d::type::camera::Profile profile("view");
    profile.orthographic(orthographic);
    profile.orthoZoom(2.0F);
    profile.fov(45.0F);
    profile.eye(glm::vec3(0.5F, 0.25F, 5.0F));
    profile.lookat(glm::vec3(0.0F));
    profile.clipping(glm::vec2(0.1F, 100.0F));
    profile.size(glm::uvec2(size, size));
    profile.pixelAspect(1.0F);
    v3d::type::camera::Camera result(v3d::editor::scene::item::rightHanded(profile));
    result.createProjection();
    result.createView();
    return result;
}

/**
 * Draw into a fresh target with depth, and read it back.
 **/
boost::shared_ptr<v3d::image::Image> drawn(v3d::test::Headless* headless, const std::string& name, const std::vector<Submit>& submits, bool orthographic = false) {
    using v3d::render::realtime::frame::RenderTarget;
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{ .width = size, .height = size, .colour = colourFormat, .depth = true });
    const v3d::type::camera::Camera view = camera(orthographic);
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("view");
    pass->target(target);
    pass->clearColour(glm::vec4(0.2F, 0.3F, 0.4F, 1.0F));
    pass->depth(true);
    pass->camera(view.view(), view.projection());
    for (const Submit& submit : submits) {
        submit(view, pass.get());
    }
    const boost::shared_ptr<v3d::image::Image> picture = headless->picture(frame, *target, "data_out/" + name + ".png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless->silent());
    return picture;
}

/**
 * How many pixels of two pictures differ by more than the rounding of a blend.
 **/
std::size_t different(const v3d::image::Image& one, const v3d::image::Image& two) {
    std::size_t count = 0;
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(size) * size; pixel++) {
        for (std::size_t channel = 0; channel < 4; channel++) {
            if (std::abs(static_cast<int>(one.data()[(pixel * 4) + channel]) - static_cast<int>(two.data()[(pixel * 4) + channel])) > 2) {
                count++;
                break;
            }
        }
    }
    return count;
}

/**
 * The pixel a world point is drawn on.
 **/
glm::ivec3 at(const v3d::image::Image& picture, const glm::vec3& point, bool orthographic = false) {
    int viewport[4] = { 0, 0, static_cast<int>(size), static_cast<int>(size) };
    const glm::vec3 place = camera(orthographic).project(point, viewport);
    const std::size_t index = ((static_cast<std::size_t>(place.y) * size) + static_cast<std::size_t>(place.x)) * 4;
    return glm::ivec3(picture.data()[index], picture.data()[index + 1], picture.data()[index + 2]);
}

/**
 * A figure drawn by the engine's own calls from its rig and its pose, with nothing of the editor's
 * views between.
 **/
Submit engine(v3d::test::Headless* headless, const CutOut& cut) {
    return [headless, &cut](const v3d::type::camera::Camera& /*view*/, Pass* pass) {
        v3d::editor::scene::figure::Rigs rigs;
        const v3d::editor::scene::figure::Rigs::Made made = rigs.of(cut.scene, *cut.figure);
        BOOST_REQUIRE(made.has_value());
        const v3d::editor::scene::evaluation::Evaluation evaluation = cut.scene.evaluate();
        std::vector<rig::Part> parts;
        rig::parts((*made)->rig, (*made)->pose(cut.scene, evaluation), 0, &parts);
        std::vector<v3d::render::realtime::resource::TextureHandle> textures;
        for (const rig::Image& image : (*made)->rig.images) {
            textures.push_back(headless->context->textures()->texture(v3d::image::Factory().read((cut.project / image.texture).string()).value()).value());
        }
        v3d::render::realtime::canvas::World world;
        v3d::render::realtime::canvas::Figure().draw(parts, textures, evaluation.placed(cut.figure->id()).world, &world);
        headless->context->worldQuads()->submit(world, pass);
    };
}

/**
 * The figures drawn as the editor's views draw them.
 **/
Submit views(v3d::editor::view::figure::Pass* parts, const CutOut& cut) {
    return [parts, &cut](const v3d::type::camera::Camera& view, Pass* pass) { parts->submit(cut.figures.get(), cut.scene, view, pass); };
}

/**
 * The figures drawn with the weights of their meshes over them.
 **/
Submit weighed(v3d::editor::view::figure::Pass* parts, const CutOut& cut, const v3d::editor::view::weight::Shown& shown) {
    return [parts, &cut, &shown](const v3d::type::camera::Camera& view, Pass* pass) {
        parts->submit(cut.figures.get(), cut.scene, view, pass, v3d::editor::view::figure::Pass::Depth::Tested, &shown);
    };
}

/**
 * Whether a pixel is a colour of an image with half of a weight's colour over it, within the
 * rounding of a blend. The weight's colour has channels from 0 to 1.
 **/
bool halfOver(const glm::ivec3& pixel, const glm::u8vec4& image, const glm::vec3& weight) {
    const glm::vec3 wanted = (glm::vec3(image) + (weight * 255.0F)) / 2.0F;
    const glm::vec3 apart = glm::abs(glm::vec3(pixel) - wanted);
    return apart.r <= 2.0F && apart.g <= 2.0F && apart.b <= 2.0F;
}

/**
 * Two joints posed and three images over each other, the last of them the look of the case.
 **/
void pose(CutOut* cut, const flat::Slot& look) {
    cut->image("body.png", plain(RED));
    cut->image("arm.png", half(GREEN));
    cut->image("hand.png", plain(GREY));
    const boost::shared_ptr<flat::Joint> arm = cut->joint("arm", cut->root);
    arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = 30.0F } });
    cut->figure->translation(glm::vec3(-0.2F, 0.0F, 0.3F));
    cut->figure->rotation(glm::quat(glm::radians(glm::vec3(10.0F, 20.0F, 0.0F))));
    cut->slot("body", *cut->root, "body.png", { .size = glm::vec2(1.0F, 1.6F) });
    cut->slot("arm", *arm, "arm.png", { .size = glm::vec2(1.2F, 0.8F) });
    cut->slot("hand", *arm, "hand.png", { .translation = glm::vec2(-0.3F, 0.1F), .size = glm::vec2(0.9F, 0.9F) }, look);
}

BOOST_AUTO_TEST_SUITE(figure_pass_test)

/**
 * A posed figure is what the engine's own calls draw from the same rig, in each blend mode and
 * with a dark colour, in a perspective view and an orthographic one.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_drawn_as_the_engine_draws_it) {
    v3d::test::Headless headless(colourFormat, size, size);
    const std::vector<flat::Slot> looks{ { .blend = flat::Blend::Normal }, { .blend = flat::Blend::Additive }, { .blend = flat::Blend::Multiply },
        { .blend = flat::Blend::Screen }, { .colour = glm::vec4(0.5F, 0.9F, 1.0F, 0.7F), .dark = glm::vec3(0.6F, 0.1F, 0.5F) } };
    std::vector<boost::shared_ptr<v3d::image::Image>> pictures;
    for (const flat::Slot& look : looks) {
        BOOST_TEST_CONTEXT("look " << pictures.size()) {
            CutOut cut("pass");
            pose(&cut, look);
            v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
            for (const bool orthographic : { true, false }) {
                const boost::shared_ptr<v3d::image::Image> empty = drawn(&headless, "figure_empty", {}, orthographic);
                const boost::shared_ptr<v3d::image::Image> wanted = drawn(&headless, "figure_engine", { engine(&headless, cut) }, orthographic);
                const boost::shared_ptr<v3d::image::Image> given = drawn(&headless, "figure_view", { views(&parts, cut) }, orthographic);
                BOOST_CHECK_EQUAL(different(*given, *wanted), 0U);
                BOOST_CHECK_GT(different(*given, *empty), 300U);
                pictures.push_back(given);
            }
            BOOST_CHECK(cut.reports.empty());
        }
    }
    // the looks are unlike each other, so none of them was left out of both pictures
    for (std::size_t one = 1; one < pictures.size(); one += 2) {
        for (std::size_t two = one + 2; two < pictures.size(); two += 2) {
            BOOST_CHECK_GT(different(*pictures[one], *pictures[two]), 20U);
        }
    }
}

/**
 * A view's picture shows the part that a click there finds, at each point well inside a part. The
 * renders are held to the same parts in FigurePicturesTest.
 *
 * Covers the base: 36eb38bc0 has the view's pass and the picker. Checked by having partAt() take
 * the first part it hits rather than the last, which fails this case.
 **/
BOOST_AUTO_TEST_CASE(a_view_has_the_part_in_front_that_a_click_finds) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::test::Fan fan("fan");
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    for (const bool orthographic : { true, false }) {
        BOOST_TEST_CONTEXT((orthographic ? "orthographic" : "perspective")) {
            fan.held(*drawn(&headless, "figure_fan", { views(&parts, fan) }, orthographic), camera(orthographic));
        }
    }
    BOOST_CHECK(fan.reports.empty());
}

/**
 * Regions made meshes and bound to their joints are drawn as the regions were, and bend with one of
 * the joints as the engine draws them.
 **/
BOOST_AUTO_TEST_CASE(a_bent_mesh_is_drawn_as_the_engine_draws_it) {
    namespace figure = v3d::editor::command::figure;
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("mesh_pass");
    pose(&cut, {});
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const boost::shared_ptr<v3d::image::Image> regions = drawn(&headless, "figure_regions", { views(&parts, cut) });
    // the case's scene, which outlives the commands
    const boost::shared_ptr<v3d::editor::scene::Scene> scene(boost::shared_ptr<void>(), &cut.scene);
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    for (const char* const name : { "body", "arm", "hand" }) {
        const figure::Change::Subject subject{ .scene = scene, .figure = cut.figure, .slot = name, .region = name };
        done(figure::makeMesh(subject, {}));
        done(figure::bindRegion(subject, {}));
    }
    BOOST_CHECK_LE(different(*drawn(&headless, "figure_meshes", { views(&parts, cut) }), *regions), 4U);

    const boost::shared_ptr<flat::Joint> arm = v3d::editor::scene::item::as<flat::Joint>(cut.scene.named("arm"));
    done(figure::weighRegion({ .scene = scene, .figure = cut.figure, .slot = "body", .region = "body" }, { .points = { 2, 3 }, .joint = arm, .weight = 0.5F }));
    arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = -40.0F } });
    const boost::shared_ptr<v3d::image::Image> bent = drawn(&headless, "figure_bent", { views(&parts, cut) });
    BOOST_CHECK_GT(different(*bent, *regions), 100U);
    BOOST_CHECK_EQUAL(different(*bent, *drawn(&headless, "figure_bent_engine", { engine(&headless, cut) })), 0U);
    BOOST_CHECK(cut.reports.empty());
}

/**
 * A clip shows the parts after it on its own side only, from its slot to its end slot, and each
 * part past that whole. With no end it runs to the front.
 **/
BOOST_AUTO_TEST_CASE(a_clip_runs_from_its_slot_to_its_end) {
    namespace figure = v3d::editor::command::figure;
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("clip");
    cut.image("red.png", plain(RED));
    cut.image("grey.png", plain(GREY));
    // the red part covers the left and the middle, and the grey one the right
    cut.slot("body", *cut.root, "red.png", { .translation = glm::vec2(-0.5F, 0.0F), .size = glm::vec2(1.0F, 2.0F) });
    cut.slot("hand", *cut.root, "grey.png", { .translation = glm::vec2(0.5F, 0.0F), .size = glm::vec2(1.0F, 2.0F) });
    // the case's scene, which outlives the commands
    const boost::shared_ptr<v3d::editor::scene::Scene> scene(boost::shared_ptr<void>(), &cut.scene);
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    const figure::Change::Subject mask{ .scene = scene, .figure = cut.figure, .slot = "mask", .region = "mask" };
    done(figure::addSlot(mask, cut.root, "mask"));
    done(figure::reorderSlot(mask, 0));
    done(figure::addClip(mask, { .points = { { -0.9F, 0.0F }, { 0.9F, 0.0F }, { 0.9F, 0.9F }, { -0.9F, 0.9F } } }, { .slot = "body" }, "mask"));
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const glm::ivec3 red(RED.r, RED.g, RED.b);
    const glm::ivec3 grey(GREY.r, GREY.g, GREY.b);
    /** Whether each part shows above the middle, where the clip is, and below it. **/
    struct Shown final {
        bool redIn, redOut, greyIn, greyOut;
    };
    const auto check = [&](const std::string& name, const Shown& wanted) {
        BOOST_TEST_CONTEXT(name) {
            const boost::shared_ptr<v3d::image::Image> picture = drawn(&headless, name, { views(&parts, cut) }, true);
            BOOST_CHECK_EQUAL(at(*picture, glm::vec3(-0.5F, 0.5F, 0.0F), true) == red, wanted.redIn);
            BOOST_CHECK_EQUAL(at(*picture, glm::vec3(-0.5F, -0.5F, 0.0F), true) == red, wanted.redOut);
            BOOST_CHECK_EQUAL(at(*picture, glm::vec3(0.5F, 0.5F, 0.0F), true) == grey, wanted.greyIn);
            BOOST_CHECK_EQUAL(at(*picture, glm::vec3(0.5F, -0.5F, 0.0F), true) == grey, wanted.greyOut);
            BOOST_CHECK_EQUAL(different(*picture, *drawn(&headless, "figure_clip_engine", { engine(&headless, cut) }, true)), 0U);
        }
    };
    check("figure_clip", { .redIn = true, .redOut = false, .greyIn = true, .greyOut = true });
    done(figure::endClip(mask, { .outside = true }));
    check("figure_clip_outside", { .redIn = false, .redOut = true, .greyIn = true, .greyOut = true });
    done(figure::endClip(mask, { .slot = "", .outside = false }));
    check("figure_clip_to_the_front", { .redIn = true, .redOut = false, .greyIn = true, .greyOut = false });
    BOOST_CHECK(cut.reports.empty());
}

/**
 * A mesh before the figure hides what it covers of it, and one behind it is covered. A figure
 * lying in the surface of a mesh covers it.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_and_a_figure_hide_each_other_by_depth) {
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("depth");
    cut.image("body.png", plain(RED));
    cut.slot("body", *cut.root, "body.png", { .size = glm::vec2(2.0F, 2.0F) });
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cut.scene.add(cube);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const Submit surfaces = [&](const v3d::type::camera::Camera& /*view*/, Pass* pass) {
        shaded.submit(cut.scene, v3d::editor::view::ViewPort::Display{}, pass);
    };
    const glm::ivec3 red(RED.r, RED.g, RED.b);
    const glm::vec3 beside(-0.85F, 0.8F, 0.0F);

    cube->translation(glm::vec3(0.0F, 0.0F, 1.5F));
    const boost::shared_ptr<v3d::image::Image> before = drawn(&headless, "figure_mesh_before", { surfaces, views(&parts, cut) });
    BOOST_CHECK_EQUAL(different(*before, *drawn(&headless, "figure_mesh_before_engine", { surfaces, engine(&headless, cut) })), 0U);
    const glm::vec3 front(0.0F, 0.0F, 2.0F);
    BOOST_CHECK(at(*before, front) == at(*drawn(&headless, "figure_mesh_alone", { surfaces }), front));
    BOOST_CHECK(at(*before, front) != red);
    BOOST_CHECK(at(*before, beside) == red);

    cube->translation(glm::vec3(0.0F, 0.0F, -1.5F));
    BOOST_CHECK(at(*drawn(&headless, "figure_mesh_behind", { surfaces, views(&parts, cut) }), glm::vec3(0.0F)) == red);

    // the cube's near face is in the plane of the figure
    cube->translation(glm::vec3(0.0F, 0.0F, -0.5F));
    for (const bool orthographic : { true, false }) {
        const boost::shared_ptr<v3d::image::Image> level = drawn(&headless, "figure_mesh_level", { surfaces, views(&parts, cut) }, orthographic);
        for (const glm::vec3& point : { glm::vec3(0.0F), glm::vec3(-0.3F, 0.35F, 0.0F), glm::vec3(0.4F, -0.4F, 0.0F) }) {
            BOOST_CHECK(at(*level, point, orthographic) == red);
        }
    }
}

/**
 * The parts cover a line behind the figure and one in its plane. A line before it stays.
 **/
BOOST_AUTO_TEST_CASE(a_line_shows_only_before_a_figure) {
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("lines");
    cut.image("body.png", plain(RED));
    cut.slot("body", *cut.root, "body.png", { .size = glm::vec2(2.0F, 2.0F) });
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const auto across = [&](float depth) {
        return [&headless, depth](const v3d::type::camera::Camera& /*view*/, Pass* pass) {
            v3d::render::realtime::canvas::Line lines;
            lines.line(glm::vec3(-0.8F, 0.0F, depth), glm::vec3(0.8F, 0.0F, depth), glm::vec4(1.0F));
            headless.context->lines()->submit(lines, pass);
        };
    };
    for (const bool orthographic : { true, false }) {
        const boost::shared_ptr<v3d::image::Image> alone = drawn(&headless, "figure_no_line", { views(&parts, cut) }, orthographic);
        const auto shown = [&](float depth) {
            return different(*alone, *drawn(&headless, "figure_line", { across(depth), views(&parts, cut) }, orthographic));
        };
        BOOST_CHECK_EQUAL(shown(-0.5F), 0U);
        BOOST_CHECK_EQUAL(shown(0.0F), 0U);
        BOOST_CHECK_GT(shown(0.5F), 15U);
    }
}

/**
 * Parts that write their depth are drawn as they are without it. They hide a line behind them where
 * they hide at least half of what is there: not through a clear corner, and not behind an additive
 * part. A two-coloured part hides it as a plain one does. A line before them is whole.
 **/
BOOST_AUTO_TEST_CASE(a_line_drawn_after_the_parts_is_hidden_behind_them) {
    using Depth = v3d::editor::view::figure::Pass::Depth;
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("after");
    cut.image("plain.png", plain(RED));
    cut.image("half.png", half(RED));
    const glm::vec2 side(0.9F);
    cut.slot("plain", *cut.root, "plain.png", { .translation = glm::vec2(-0.5F, 0.5F), .size = side });
    cut.slot("half", *cut.root, "half.png", { .translation = glm::vec2(0.5F, 0.5F), .size = side });
    cut.slot("dark", *cut.root, "plain.png", { .translation = glm::vec2(-0.5F, -0.5F), .size = side }, { .dark = glm::vec3(0.0F, 0.2F, 0.3F) });
    cut.slot("light", *cut.root, "plain.png", { .translation = glm::vec2(0.5F, -0.5F), .size = side }, { .blend = flat::Blend::Additive });
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const auto submit = [&](Depth depth) {
        return [&parts, &cut, depth](const v3d::type::camera::Camera& view, Pass* pass) { parts.submit(cut.figures.get(), cut.scene, view, pass, depth); };
    };
    const auto across = [&](float up, float depth) {
        return [&headless, up, depth](const v3d::type::camera::Camera& /*view*/, Pass* pass) {
            v3d::render::realtime::canvas::Line lines;
            lines.line(glm::vec3(-0.95F, up, depth), glm::vec3(0.95F, up, depth), glm::vec4(1.0F));
            headless.context->lines()->submit(lines, pass);
        };
    };
    const boost::shared_ptr<v3d::image::Image> alone = drawn(&headless, "figure_depth_none", { submit(Depth::Tested) }, true);
    BOOST_CHECK_EQUAL(different(*alone, *drawn(&headless, "figure_depth", { submit(Depth::Written) }, true)), 0U);
    // the rows a line may be on, a little to either side of a point
    const auto lined = [&](const v3d::image::Image& picture, const glm::vec3& point) {
        bool found = false;
        for (const float off : { -0.08F, -0.04F, 0.0F, 0.04F, 0.08F }) {
            found = found || at(picture, point + glm::vec3(0.0F, off, 0.0F), true) == glm::ivec3(255);
        }
        return found;
    };
    for (const float depth : { -0.5F, 0.5F }) {
        BOOST_TEST_CONTEXT("a line at " << depth) {
            const bool before = depth > 0.0F;
            const auto upper = drawn(&headless, "figure_depth_upper", { submit(Depth::Written), across(0.6F, depth) }, true);
            BOOST_CHECK_EQUAL(lined(*upper, glm::vec3(-0.5F, 0.6F, depth)), before);
            BOOST_CHECK_EQUAL(lined(*upper, glm::vec3(0.2F, 0.6F, depth)), before);
            BOOST_CHECK(lined(*upper, glm::vec3(0.8F, 0.6F, depth)));
            const auto lower = drawn(&headless, "figure_depth_lower", { submit(Depth::Written), across(-0.4F, depth) }, true);
            BOOST_CHECK_EQUAL(lined(*lower, glm::vec3(-0.5F, -0.4F, depth)), before);
            BOOST_CHECK(lined(*lower, glm::vec3(0.5F, -0.4F, depth)));
        }
    }
}

/**
 * The farther figure is drawn first, whatever the order of the scene.
 **/
BOOST_AUTO_TEST_CASE(a_nearer_figure_covers_a_farther_one) {
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("order");
    cut.image("body.png", plain(RED));
    cut.image("other.png", plain(GREY));
    cut.slot("body", *cut.root, "body.png", { .size = glm::vec2(1.0F, 1.0F) });
    const boost::shared_ptr<flat::Figure> closer = cut.figure;
    cut.figure = boost::make_shared<flat::Figure>();
    cut.scene.add(cut.figure);
    cut.slot("other", *cut.joint("other", cut.figure), "other.png", { .size = glm::vec2(1.0F, 1.0F) });
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });

    closer->translation(glm::vec3(0.0F, 0.0F, 0.5F));
    BOOST_CHECK(at(*drawn(&headless, "figure_near", { views(&parts, cut) }), closer->translation()) == glm::ivec3(RED.r, RED.g, RED.b));
    closer->translation(glm::vec3(0.0F, 0.0F, -0.5F));
    BOOST_CHECK(at(*drawn(&headless, "figure_far", { views(&parts, cut) }), glm::vec3(0.0F)) == glm::ivec3(GREY.r, GREY.g, GREY.b));
}

/**
 * A hidden figure draws nothing. A hidden joint takes its parts with it.
 **/
BOOST_AUTO_TEST_CASE(a_hidden_figure_is_not_drawn) {
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("hidden");
    pose(&cut, {});
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const boost::shared_ptr<v3d::image::Image> empty = drawn(&headless, "figure_none", {});
    const boost::shared_ptr<v3d::image::Image> whole = drawn(&headless, "figure_whole", { views(&parts, cut) });
    const boost::shared_ptr<v3d::editor::scene::item::Item> arm = cut.scene.named("arm");

    arm->shown({ .views = false });
    const boost::shared_ptr<v3d::image::Image> body = drawn(&headless, "figure_body", { views(&parts, cut) });
    BOOST_CHECK_GT(different(*body, *empty), 100U);
    BOOST_CHECK_GT(different(*body, *whole), 100U);
    arm->shown({});
    BOOST_CHECK_EQUAL(different(*drawn(&headless, "figure_again", { views(&parts, cut) }), *whole), 0U);
    cut.figure->shown({ .views = false });
    BOOST_CHECK_EQUAL(different(*drawn(&headless, "figure_hidden", { views(&parts, cut) }), *empty), 0U);
}

/**
 * An image is uploaded once however often it is drawn, and again when its file has changed. A part
 * whose image is missing is plain, in the colour of its slot.
 **/
BOOST_AUTO_TEST_CASE(an_image_is_uploaded_once_and_again_when_it_changes) {
    v3d::test::Headless headless(colourFormat, size, size);
    CutOut cut("uploads");
    cut.image("body.png", plain(RED));
    cut.slot("body", *cut.root, "body.png", { .translation = glm::vec2(-0.5F, 0.0F), .size = glm::vec2(0.8F, 1.0F) });
    cut.slot("more", *cut.root, "body.png", { .translation = glm::vec2(-0.5F, 0.9F), .size = glm::vec2(0.5F, 0.5F) });
    cut.slot("lost", *cut.root, "lost.png", { .translation = glm::vec2(0.5F, 0.0F), .size = glm::vec2(0.8F, 1.0F) }, { .colour = glm::vec4(0.0F, 0.0F, 1.0F, 1.0F) });
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const auto picture = [&]() {
        const boost::shared_ptr<v3d::image::Image> made = drawn(&headless, "figure_upload", { views(&parts, cut) });
        parts.collect();
        return made;
    };
    const glm::vec3 body(-0.5F, 0.0F, 0.0F);
    BOOST_CHECK(at(*picture(), body) == glm::ivec3(RED.r, RED.g, RED.b));
    BOOST_CHECK(at(*picture(), glm::vec3(0.5F, 0.0F, 0.0F)) == glm::ivec3(0, 0, 255));
    BOOST_CHECK_EQUAL(parts.uploads(), 1U);
    BOOST_REQUIRE_EQUAL(cut.reports.size(), 1U);
    BOOST_CHECK(cut.reports.front().contains("lost.png"));

    cut.image("body.png", half(GREY));
    boost::filesystem::last_write_time(cut.project / "body.png", 1000);
    cut.figures->images().refresh(cut.scene.images());
    cut.figures->images().refresh(cut.scene.images());
    BOOST_CHECK(at(*picture(), body + glm::vec3(-0.2F, -0.3F, 0.0F)) == glm::ivec3(GREY.r, GREY.g, GREY.b));
    BOOST_CHECK_EQUAL(parts.uploads(), 2U);

    // what is not drawn for a frame is let go, and comes back when it is
    cut.figure->shown({ .views = false });
    picture();
    cut.figure->shown({});
    picture();
    BOOST_CHECK_EQUAL(parts.uploads(), 3U);
}

/**
 * A point wholly in the chosen group is red over its image, and one out of it is blue. The image
 * shows through both. With no weights shown the picture is what it was before.
 **/
BOOST_AUTO_TEST_CASE(weights_are_drawn_over_the_image) {
    v3d::test::Headless headless(colourFormat, size, size);
    const Sleeved cut("weights");
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const boost::shared_ptr<v3d::image::Image> before = drawn(&headless, "figure_weights_off", { views(&parts, cut) }, true);
    BOOST_CHECK_EQUAL(parts.weightUploads(), 0U);
    v3d::editor::view::weight::Shown shown{ .group = "arm" };
    for (const bool orthographic : { true, false }) {
        BOOST_TEST_CONTEXT((orthographic ? "orthographic" : "perspective")) {
            const boost::shared_ptr<v3d::image::Image> picture = drawn(&headless, "figure_weights", { weighed(&parts, cut, shown) }, orthographic);
            BOOST_CHECK(halfOver(at(*picture, glm::vec3(-0.15F, 0.5F, 0.0F), orthographic), RED, WHOLE));
            BOOST_CHECK(halfOver(at(*picture, glm::vec3(0.15F, 0.5F, 0.0F), orthographic), GREY, WHOLE));
            BOOST_CHECK(halfOver(at(*picture, glm::vec3(-0.15F, -0.5F, 0.0F), orthographic), RED, NONE));
            BOOST_CHECK(halfOver(at(*picture, glm::vec3(0.15F, -0.5F, 0.0F), orthographic), GREY, NONE));
        }
    }
    shown.group = "root";
    const boost::shared_ptr<v3d::image::Image> other = drawn(&headless, "figure_weights_root", { weighed(&parts, cut, shown) }, true);
    BOOST_CHECK(halfOver(at(*other, glm::vec3(0.15F, -0.5F, 0.0F), true), GREY, WHOLE));
    BOOST_CHECK(halfOver(at(*other, glm::vec3(0.15F, 0.5F, 0.0F), true), GREY, NONE));

    // a mesh without the group, and one with several while none is chosen, are as they were
    const std::size_t bytes = static_cast<std::size_t>(size) * size * 4;
    for (const char* const group : { "tail", "" }) {
        shown.group = group;
        const boost::shared_ptr<v3d::image::Image> plainly = drawn(&headless, "figure_weights_none", { weighed(&parts, cut, shown) }, true);
        BOOST_CHECK(std::equal(plainly->data(), plainly->data() + bytes, before->data()));
    }
    const boost::shared_ptr<v3d::image::Image> after = drawn(&headless, "figure_weights_off_again", { views(&parts, cut) }, true);
    BOOST_CHECK(std::equal(after->data(), after->data() + bytes, before->data()));
    BOOST_CHECK(cut.reports.empty());
}

/**
 * The colours are where the joints bend the mesh to, and are uploaded again only when a weight or
 * the pose is another. A linked mesh shows its source's weights where it is itself.
 **/
BOOST_AUTO_TEST_CASE(weights_follow_a_bent_mesh) {
    namespace command = v3d::editor::command::figure;
    v3d::test::Headless headless(colourFormat, size, size);
    Sleeved cut("bent_weights");
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const v3d::editor::view::weight::Shown shown{ .group = "arm" };
    const auto picture = [&](bool orthographic = true) {
        const boost::shared_ptr<v3d::image::Image> made = drawn(&headless, "figure_bent_weights", { weighed(&parts, cut, shown) }, orthographic);
        parts.collect();
        return made;
    };
    picture();
    picture(false);
    BOOST_CHECK_EQUAL(parts.weightUploads(), 1U);
    // where the figure stands and what is selected are no part of what is uploaded
    cut.figure->translation(glm::vec3(0.1F, 0.0F, 0.0F));
    cut.arm->selected(true);
    BOOST_CHECK(halfOver(at(*picture(), glm::vec3(-0.05F, 0.5F, 0.0F), true), RED, WHOLE));
    cut.figure->translation(glm::vec3(0.0F));
    picture();
    BOOST_CHECK_EQUAL(parts.weightUploads(), 1U);

    cut.arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.0F) } });
    const boost::shared_ptr<v3d::image::Image> bent = picture();
    BOOST_CHECK_EQUAL(parts.weightUploads(), 2U);
    BOOST_CHECK(halfOver(at(*bent, glm::vec3(0.65F, 0.5F, 0.0F), true), GREY, WHOLE));
    BOOST_CHECK(halfOver(at(*bent, glm::vec3(0.15F, -0.5F, 0.0F), true), GREY, NONE));
    BOOST_CHECK(at(*bent, glm::vec3(-0.15F, 0.5F, 0.0F), true) == at(*bent, glm::vec3(-0.9F, 0.0F, 0.0F), true));

    Sleeved::done(command::weighRegion(cut.sleeve, { .points = { 0, 1, 2, 3 }, .joint = cut.arm, .weight = 1.0F }));
    BOOST_CHECK(halfOver(at(*picture(), glm::vec3(0.65F, -0.5F, 0.0F), true), GREY, WHOLE));
    BOOST_CHECK_EQUAL(parts.weightUploads(), 3U);

    // a linked mesh is bound as its source is, whatever joint its slot stands on
    const boost::shared_ptr<flat::Joint> side = cut.joint("side", cut.root);
    command::Change::Subject copy = cut.sleeve;
    copy.slot = "copy";
    Sleeved::done(command::addSlot(copy, side, "copy"));
    Sleeved::done(command::linkMesh(cut.sleeve, {}, { .slot = "copy" }));
    BOOST_REQUIRE_EQUAL(cut.figure->setup().attachments.size(), 2U);
    Sleeved::done(command::weighRegion(cut.sleeve, { .points = { 0, 1, 2, 3, 4, 5, 6, 7 }, .joint = cut.root, .weight = 1.0F }));
    // both meshes lie in one place, so the blue is laid on twice
    const glm::ivec3 twice = at(*picture(), glm::vec3(0.15F, 0.5F, 0.0F), true);
    const glm::vec3 wanted = (glm::vec3(GREY) + (NONE * 255.0F * 3.0F)) / 4.0F;
    BOOST_CHECK_LE(std::abs(static_cast<float>(twice.r) - wanted.r), 2.0F);
    BOOST_CHECK_LE(std::abs(static_cast<float>(twice.b) - wanted.b), 2.0F);
    BOOST_CHECK(cut.reports.empty());
}

/**
 * A clip cuts the colours as it cuts the image, and a nearer figure covers them.
 **/
BOOST_AUTO_TEST_CASE(what_hides_a_mesh_hides_its_weights) {
    namespace command = v3d::editor::command::figure;
    v3d::test::Headless headless(colourFormat, size, size);
    Sleeved cut("hidden_weights");
    const command::Change::Subject mask{ .scene = cut.held, .figure = cut.figure, .slot = "mask", .region = "mask" };
    Sleeved::done(command::addSlot(mask, cut.root, "mask"));
    Sleeved::done(command::reorderSlot(mask, 0));
    Sleeved::done(command::addClip(mask, { .points = { { -0.9F, 0.3F }, { 0.9F, 0.3F }, { 0.9F, 0.95F }, { -0.9F, 0.95F } } }, {}, "mask"));
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const v3d::editor::view::weight::Shown shown{ .group = "arm" };
    const boost::shared_ptr<v3d::image::Image> clipped = drawn(&headless, "figure_weights_clipped", { weighed(&parts, cut, shown) }, true);
    BOOST_CHECK(halfOver(at(*clipped, glm::vec3(0.15F, 0.6F, 0.0F), true), GREY, WHOLE));
    BOOST_CHECK(at(*clipped, glm::vec3(0.15F, -0.5F, 0.0F), true) == at(*clipped, glm::vec3(-0.9F, 0.0F, 0.0F), true));

    cut.image("cover.png", plain(glm::u8vec4(GREEN.r, GREEN.g, GREEN.b, 255U)));
    cut.figure = boost::make_shared<flat::Figure>();
    cut.scene.add(cut.figure);
    cut.slot("cover", *cut.joint("cover", cut.figure), "cover.png", { .size = glm::vec2(1.0F, 1.8F) });
    cut.figure->translation(glm::vec3(0.0F, 0.0F, 0.5F));
    const boost::shared_ptr<v3d::image::Image> covered = drawn(&headless, "figure_weights_covered", { weighed(&parts, cut, shown) }, true);
    BOOST_CHECK(at(*covered, glm::vec3(0.15F, 0.6F, 0.5F), true) == glm::ivec3(GREEN.r, GREEN.g, GREEN.b));
    cut.figure->translation(glm::vec3(0.0F, 0.0F, -0.5F));
    const boost::shared_ptr<v3d::image::Image> over = drawn(&headless, "figure_weights_over", { weighed(&parts, cut, shown) }, true);
    BOOST_CHECK(halfOver(at(*over, glm::vec3(0.15F, 0.6F, 0.0F), true), GREY, WHOLE));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
