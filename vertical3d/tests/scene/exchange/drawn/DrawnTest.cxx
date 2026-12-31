/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/interchange/Channel.h>
#include <api/interchange/figure/Look.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/tests/Validate.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Constant.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace change = v3d::editor::command::figure;
namespace flat = scene::item::flat;
namespace rig = v3d::animation::rig;
namespace interchange = v3d::interchange;
using Blend = rig::Slot::Blend;
using scene::exchange::Export;
using scene::figure::Translation;
using v3d::animation::Curve;
using Joint = boost::shared_ptr<flat::Joint>;
using Path = interchange::Channel::Path;

/** The frames the cases compare, which are those read_exports.py records and some between keys. **/
constexpr std::array<float, 5> FRAMES{ 0.0F, 5.0F, 13.0F, 18.0F, 24.0F };

/** How near a point is to its place. A skeleton's scales are kept in half precision. **/
constexpr float NEAR = 2e-3F;

/**
 * A figure whose parts move in each way there is, over 25 frames.
 *
 * The body turns a turn and a half, and the arm swings on it. The hand is sheared and does not take
 * the arm's scale. A sleeve is bound to the body and the arm, and a glove to the arm and the hand.
 * A clip on the body covers three parts. One is a badge on the body, half inside. One is a flag
 * that the arm moves through it. The last is a tag it leaves nothing of. The trim, the glow, the
 * shade and the mist in front of them are tinted and blended.
 **/
struct Moved : v3d::editor::test::CutOut {
    explicit Moved(const std::string& name) : CutOut(name), body(joint("body", root)), arm(joint("arm", body)), hand(joint("hand", arm)) {
        image("paint.png", v3d::editor::test::half(glm::u8vec4(200U, 100U, 50U, 128U)));
        image("cloth.png", v3d::editor::test::plain(glm::u8vec4(30U, 60U, 250U, 255U)));
        scene.timeline({ .rate = 24.0F, .start = 0, .end = 24 });
        figure->translation(glm::vec3(3.0F, 1.0F, -2.0F));
        figure->rotation(glm::vec3(20.0F, 35.0F, 0.0F));
        body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(1.5F, 1.5F) } });
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = -30.0F } });
        arm->length(1.0F);
        hand->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .shear = glm::vec2(0.0F, 10.0F) }, .inherit = flat::Inherit::NoScale });

        slot("back", *body, "paint.png", { .size = glm::vec2(2.0F) });
        slot("sleeve", *arm, "cloth.png", { .size = glm::vec2(2.0F, 0.5F) });
        slot("glove", *arm, "cloth.png", { .size = glm::vec2(2.0F, 0.5F) });
        slot("fist", *hand, "paint.png", { .size = glm::vec2(0.5F) });
        slot("mask", *body, "paint.png", {});
        slot("badge", *body, "paint.png", { .size = glm::vec2(1.0F) });
        slot("tag", *body, "paint.png", { .translation = glm::vec2(-3.0F, 0.0F) });
        slot("flag", *arm, "cloth.png", { .size = glm::vec2(1.0F) });
        slot("trim", *arm, "cloth.png", { .size = glm::vec2(0.25F) }, { .colour = glm::vec4(1.0F, 0.5F, 0.25F, 0.5F), .dark = glm::vec3(0.2F, 0.4F, 0.6F) });
        slot("glow", *arm, "paint.png", { .size = glm::vec2(0.25F) }, { .blend = Blend::Additive });
        slot("shade", *arm, "paint.png", { .size = glm::vec2(0.25F) }, { .blend = Blend::Multiply });
        slot("mist", *arm, "paint.png", { .size = glm::vec2(0.25F) }, { .blend = Blend::Screen });

        run(change::makeMesh(subject("sleeve"), strip()));
        run(change::bindRegion(subject("sleeve"), { body, arm }));
        // each point follows one joint, as in the file that Blender's record was made from
        run(change::weighRegion(subject("sleeve"), { .points = { 0, 1 }, .joint = body }));
        run(change::weighRegion(subject("sleeve"), { .points = { 2, 3, 4, 5, 6, 7, 8, 9 }, .joint = arm }));
        run(change::makeMesh(subject("glove"), strip()));
        run(change::bindRegion(subject("glove"), { arm, hand }));
        run(change::weighRegion(subject("glove"), { .points = { 0, 1, 2, 3 }, .joint = arm }));
        run(change::weighRegion(subject("glove"), { .points = { 4, 5, 6, 7, 8, 9 }, .joint = hand }));
        // the right half of the badge is inside, and the flag is where the arm takes it
        run(change::addClip({ .scene = shared(), .figure = figure, .slot = "mask" },
            { .points = { glm::vec2(0.0F, -1.0F), glm::vec2(1.25F, -1.0F), glm::vec2(1.25F, 1.0F), glm::vec2(0.0F, 1.0F) } }, { .slot = "flag" }, "clip"));
        flat::Setup setup = figure->setup();
        std::ranges::find(setup.slots, "mask", &flat::Slot::name)->shows = "clip";
        BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());

        curve(body, "rotation", { { 0.0F, 0.0F }, { 18.0F, 405.0F }, { 24.0F, 540.0F } });
        curve(body, "translation.x", { { 0.0F, 0.0F }, { 18.0F, 2.0F } });
        curve(arm, "rotation", { { 0.0F, 0.0F }, { 18.0F, -40.0F }, { 24.0F, -45.0F } });
        curve(hand, "shear.x", { { 0.0F, 0.0F }, { 24.0F, 30.0F } });
    }

    /** A strip of the image along the slot's joint, two units long. **/
    static change::Tracing strip() {
        change::Tracing made;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float x = static_cast<float>(column) * 0.5F;
            made.points.insert(made.points.end(), { glm::vec2(x, -0.25F), glm::vec2(x, 0.25F) });
            made.uvs.insert(made.uvs.end(), { glm::vec2(x * 0.5F, 0.0F), glm::vec2(x * 0.5F, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                made.triangles.insert(made.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return made;
    }

    /** The scene as a command takes it. The fixture outlives every command. **/
    boost::shared_ptr<scene::Scene> shared() {
        return { boost::shared_ptr<void>(), &scene };
    }

    change::Change::Subject subject(const std::string& name) {
        return { .scene = shared(), .figure = figure, .slot = name, .region = name };
    }

    static void run(const change::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /** Key a property of a joint in straight lines. **/
    void curve(const Joint& on, const std::string& path, const std::vector<glm::vec2>& keys) {
        std::vector<Curve::Key> made;
        made.reserve(keys.size());
        for (const glm::vec2& key : keys) {
            made.push_back({ .frame = key.x, .value = key.y, .interpolation = Curve::Interpolation::Linear });
        }
        BOOST_REQUIRE(scene.curve(on->id(), path, Curve(made)));
    }

    Export exported() const {
        return scene::exchange::exportScene(scene, {}, [this](const std::string& path) { return (project / path).generic_string(); });
    }

    Translation translation() const {
        const std::expected<Translation, v3d::type::Failure> made = Translation::of(scene::figure::Source::of(scene, *figure));
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        return *made;
    }

    std::vector<rig::Part> partsAt(float frame) const {
        const Translation made = translation();
        std::vector<rig::Part> parts;
        rig::parts(made.rig, made.pose(scene, scene.evaluate(frame)), made.skin(figure->setup()), &parts);
        return parts;
    }

    /** Where the points of a slot's part are in the world. **/
    std::vector<glm::vec3> pointsAt(const std::string& name, float frame) const {
        const glm::mat4 world = scene.evaluate(frame).placed(figure->id()).world;
        const rig::Rig rigged = translation().rig;
        std::vector<glm::vec3> made;
        for (const rig::Part& part : partsAt(frame)) {
            if (rigged.slots[part.slot].name == name) {
                for (const glm::vec2& point : part.positions) {
                    made.emplace_back(world * glm::vec4(point, 0.0F, 1.0F));
                }
            }
        }
        BOOST_REQUIRE_MESSAGE(!made.empty(), name);
        return made;
    }

    /** What a render shows of a slot at a frame, cut as it is there. **/
    boost::shared_ptr<const scene::figure::Surface> surfaceAt(const std::string& name, float frame) const {
        const Translation made = translation();
        scene::figure::Surfaces surfaces([](const std::string& texture) { return scene::figure::Paint::Picture{ .file = texture }; });
        const auto& drawn = surfaces.of({ { .figure = 1, .rig = boost::make_shared<rig::Rig>(made.rig), .order = rig::rest(made.rig).order,
            .world = scene.evaluate(frame).placed(figure->id()).world, .parts = partsAt(frame) } });
        const auto found = std::ranges::find(drawn, name, [](const auto& each) { return each->slot; });
        BOOST_REQUIRE_MESSAGE(found != drawn.end(), name);
        return *found;
    }

    Joint body;
    Joint arm;
    Joint hand;
};

const interchange::Node& nodeOf(const interchange::Scene& made, std::string_view name) {
    const auto found = std::ranges::find(made.nodes, name, &interchange::Node::name);
    BOOST_REQUIRE_MESSAGE(found != made.nodes.end(), name);
    return *found;
}

const interchange::Mesh& meshOf(const interchange::Scene& made, std::string_view name) {
    const interchange::Node& node = nodeOf(made, name);
    BOOST_REQUIRE_MESSAGE(node.mesh, name);
    return made.meshes[*node.mesh];
}

bool keyed(const interchange::Scene& made, std::string_view name, Path path) {
    const std::size_t node = static_cast<std::size_t>(&nodeOf(made, name) - made.nodes.data());
    return std::ranges::any_of(made.channels, [&](const interchange::Channel& each) { return each.node == node && each.path == path; });
}

/** Write a stage that OpenUSD's validators find nothing wrong in. **/
void write(const Export& exported, const std::string& file) {
    boost::filesystem::create_directories(boost::filesystem::path(file).parent_path());
    const auto written = interchange::usd::write(exported.scene, file, 1.0, { .materialx = V3D_MATERIALX_LIBRARIES });
    BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));
    BOOST_CHECK_MESSAGE(written->empty(), (written->empty() ? std::string() : written->front()));
    interchange::usd::test::validate(file);
}

/**
 * The meshes of a stage, by the names of their prims, with each skin baked into points at each
 * frame.
 **/
std::map<std::string, pxr::UsdGeomMesh> meshesOf(const pxr::UsdStageRefPtr& stage) {
    BOOST_REQUIRE(stage);
    BOOST_REQUIRE(pxr::UsdSkelBakeSkinning(stage->Traverse()));
    std::map<std::string, pxr::UsdGeomMesh> made;
    for (const pxr::UsdPrim& prim : stage->Traverse()) {
        if (prim.IsA<pxr::UsdGeomMesh>()) {
            made.emplace(prim.GetName().GetString(), pxr::UsdGeomMesh(prim));
        }
    }
    return made;
}

std::vector<glm::vec3> placesOf(const pxr::UsdGeomMesh& mesh, float frame) {
    pxr::VtArray<pxr::GfVec3f> points;
    BOOST_REQUIRE(mesh.GetPointsAttr().Get(&points, pxr::UsdTimeCode(frame)));
    const pxr::GfMatrix4d world = mesh.ComputeLocalToWorldTransform(pxr::UsdTimeCode(frame));
    std::vector<glm::vec3> made;
    for (const pxr::GfVec3f& point : points) {
        const pxr::GfVec3d at = world.Transform(pxr::GfVec3d(point));
        made.emplace_back(at[0], at[1], at[2]);
    }
    return made;
}

std::string shown(const glm::vec3& point) {
    return std::to_string(point.x) + ", " + std::to_string(point.y) + ", " + std::to_string(point.z);
}

void checkPlaces(const std::vector<glm::vec3>& found, const std::vector<glm::vec3>& wanted) {
    BOOST_REQUIRE_EQUAL(found.size(), wanted.size());
    for (std::size_t point = 0; point < wanted.size(); point++) {
        BOOST_CHECK_MESSAGE(glm::distance(found[point], wanted[point]) < NEAR, "point " << point << " is at " << shown(found[point]) << ", not " << shown(wanted[point]));
    }
}

/** An int primvar in moya's namespace, or none. **/
std::optional<int> markOf(const pxr::UsdGeomMesh& mesh, const std::string& name) {
    const pxr::UsdGeomPrimvar mark = pxr::UsdGeomPrimvarsAPI(mesh.GetPrim()).GetPrimvar(pxr::TfToken("moya:" + name));
    int value = 0;
    return mark && mark.Get(&value) ? std::optional<int>(value) : std::nullopt;
}

BOOST_AUTO_TEST_SUITE(export_drawn_figures_test)

/**
 * A part follows its joint by keys of its node, and one that joints weight has a skin of their
 * nodes. The points of a part are keyed when its joint is sheared, or one that weights it is.
 **/
BOOST_AUTO_TEST_CASE(a_part_moves_in_the_simplest_way_that_holds_it) {
    const Moved figure("forms");
    const interchange::Scene made = figure.exported().scene;
    for (const std::string name : { "back", "badge", "flag", "trim" }) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_CHECK(keyed(made, name, Path::Translation));
            BOOST_CHECK(keyed(made, name, Path::Rotation));
            // the scales do not change, so they have no keys
            BOOST_CHECK(!keyed(made, name, Path::Scale));
            BOOST_CHECK(glm::distance(nodeOf(made, name).placement.scale, glm::vec3(1.5F, 1.5F, 1.0F)) < 1e-4F);
            BOOST_CHECK(meshOf(made, name).pointKeys.empty());
            BOOST_CHECK(!nodeOf(made, name).skin);
        }
    }
    const interchange::Node& sleeve = nodeOf(made, "sleeve");
    BOOST_REQUIRE(sleeve.skin);
    BOOST_CHECK_EQUAL(made.skins[*sleeve.skin].joints.size(), 2U);
    BOOST_CHECK_EQUAL(made.nodes[made.skins[*sleeve.skin].joints[1].node].name, "arm");
    BOOST_CHECK(meshOf(made, "sleeve").pointKeys.empty());
    for (const std::string name : { "glove", "fist" }) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_CHECK(!nodeOf(made, name).skin);
            BOOST_CHECK(!keyed(made, name, Path::Translation));
            BOOST_CHECK_EQUAL(meshOf(made, name).pointKeys.size(), 25U);
        }
    }
    BOOST_CHECK(!std::ranges::contains(made.nodes, "tag", &interchange::Node::name));
    BOOST_CHECK(!std::ranges::contains(made.nodes, "mask", &interchange::Node::name));
}

/**
 * Each point of a written stage is where rig::parts() puts it, at every frame. OpenUSD bakes the
 * skin itself, and its validators find nothing wrong with the stage.
 **/
BOOST_AUTO_TEST_CASE(a_stage_has_each_point_in_its_place) {
    const Moved figure("places");
    write(figure.exported(), "written/drawn.usda");
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/drawn.usda");
    const std::map<std::string, pxr::UsdGeomMesh> meshes = meshesOf(stage);
    BOOST_CHECK_EQUAL(meshes.size(), 10U);
    for (const float frame : FRAMES) {
        for (const std::string name : { "back", "sleeve", "glove", "fist", "trim", "glow", "shade", "mist" }) {
            BOOST_TEST_CONTEXT(name << " at frame " << frame) {
                checkPlaces(placesOf(meshes.at(name), frame), figure.pointsAt(name, frame));
            }
        }
    }
}

/**
 * A clip that stays on a part leaves it the shape a render has at every frame. A part the clip
 * moves over keeps the shape of the first frame, which goes with it, and the note names the slot
 * and the frame.
 **/
BOOST_AUTO_TEST_CASE(a_clipped_part_has_the_shape_its_clip_leaves) {
    const Moved figure("clips");
    const Export exported = figure.exported();
    write(exported, "written/clipped.usda");
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/clipped.usda");
    const std::map<std::string, pxr::UsdGeomMesh> meshes = meshesOf(stage);
    for (const float frame : FRAMES) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            const std::vector<glm::vec3> badge = placesOf(meshes.at("badge"), frame);
            // the cut of another frame can start at another corner, so the points are only looked
            // for
            for (const glm::vec3& point : figure.surfaceAt("badge", frame)->points) {
                BOOST_CHECK_MESSAGE(std::ranges::any_of(badge, [&point](const glm::vec3& each) { return glm::distance(each, point) < NEAR; }), shown(point));
            }
        }
    }
    // the flag at the first frame, moved by the matrix that moves the whole of it
    const std::vector<glm::vec3> flag = figure.surfaceAt("flag", 0.0F)->points;
    checkPlaces(placesOf(meshes.at("flag"), 0.0F), flag);
    BOOST_CHECK_GT(flag.size(), 4U);
    const auto corners = [&figure](float frame) {
        const std::vector<glm::vec3> at = figure.pointsAt("flag", frame);
        return glm::mat3(at[1] - at[0], at[3] - at[0], glm::cross(at[1] - at[0], at[3] - at[0]));
    };
    const glm::mat3 moved = corners(18.0F) * glm::inverse(corners(0.0F));
    std::vector<glm::vec3> wanted;
    wanted.reserve(flag.size());
    for (const glm::vec3& point : flag) {
        wanted.push_back((moved * (point - figure.pointsAt("flag", 0.0F)[0])) + figure.pointsAt("flag", 18.0F)[0]);
    }
    checkPlaces(placesOf(meshes.at("flag"), 18.0F), wanted);
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
    BOOST_CHECK_MESSAGE(exported.notes.front().contains("The clip over slot flag (frame 0) moves"), exported.notes.front());
}

/**
 * Each part has its figure and its place in the draw order for moya, and those that light nothing
 * say so. Each stands in front of the one before it, by a gap that numbers of the scene's size can
 * tell. A part is hidden by the joints it stands on.
 **/
BOOST_AUTO_TEST_CASE(parts_are_ordered_for_moya_and_for_others) {
    const Moved figure("order");
    figure.figure->lit(true);
    figure.arm->shown({ .views = true, .renders = false });
    const Export exported = figure.exported();
    write(exported, "written/ordered.usda");
    BOOST_CHECK(nodeOf(exported.scene, "back").renders);
    BOOST_CHECK(!nodeOf(exported.scene, "trim").renders);
    BOOST_CHECK(!nodeOf(exported.scene, "fist").renders);
    BOOST_CHECK(nodeOf(exported.scene, "fist").visible);

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/ordered.usda");
    const std::map<std::string, pxr::UsdGeomMesh> meshes = meshesOf(stage);
    const std::vector<std::pair<std::string, int>> order{ { "back", 0 }, { "sleeve", 1 }, { "glove", 2 }, { "fist", 3 }, { "badge", 5 }, { "flag", 7 }, { "trim", 8 },
        { "glow", 9 }, { "shade", 10 }, { "mist", 11 } };
    for (const float frame : FRAMES) {
        const glm::mat4 world = figure.scene.evaluate(frame).placed(figure.figure->id()).world;
        const glm::vec3 front(glm::normalize(world[2]));
        float before = -1.0F;
        for (const auto& [name, place] : order) {
            BOOST_TEST_CONTEXT(name << " at frame " << frame) {
                BOOST_CHECK_EQUAL(markOf(meshes.at(name), "figure").value_or(0), 1);
                BOOST_CHECK_EQUAL(markOf(meshes.at(name), "order").value_or(-1), place);
                const bool lightless = name == "glow" || name == "mist";
                BOOST_CHECK_EQUAL(markOf(meshes.at(name), "lightless").value_or(0), lightless ? 1 : 0);
                const pxr::GfMatrix4d to = meshes.at(name).ComputeLocalToWorldTransform(pxr::UsdTimeCode(frame));
                pxr::VtArray<pxr::GfVec3f> points;
                BOOST_REQUIRE(meshes.at(name).GetPointsAttr().Get(&points, pxr::UsdTimeCode(frame)));
                const pxr::GfVec3d at = to.Transform(pxr::GfVec3d(points[0])) - pxr::GfVec3d(world[3].x, world[3].y, world[3].z);
                const float depth = static_cast<float>((at[0] * front.x) + (at[1] * front.y) + (at[2] * front.z));
                // the scene is some ten units across, where a number is held to a millionth
                BOOST_CHECK_GT(depth - before, 5e-6F);
                BOOST_CHECK_LT(depth, 1e-3F);
                before = depth;
            }
        }
    }
}

/**
 * The preview of a part shows its image, its tint as light and its alpha, and no pattern feeds it.
 * One of another blend mode is marked for moya, and the note names it. An image that cannot be read
 * is white, with a note.
 **/
BOOST_AUTO_TEST_CASE(a_preview_shows_the_image_the_colour_and_the_alpha) {
    const Moved figure("looks");
    boost::filesystem::remove(figure.project / "paint.png");
    const Export exported = figure.exported();
    const auto lookOf = [&exported](const std::string& name) {
        const std::size_t material = *meshOf(exported.scene, name).slots.front().material;
        const auto found = std::ranges::find(exported.scene.looks, material, &interchange::figure::Look::material);
        BOOST_REQUIRE(found != exported.scene.looks.end());
        return *found;
    };
    const auto inputOf = [](const interchange::figure::Look& look, const std::string& input) { return look.preview.surface->inputs.at(input); };
    const interchange::figure::Look trim = lookOf("trim");
    BOOST_CHECK(!trim.blended);
    BOOST_CHECK(trim.preview.nodes.empty());
    const auto shows = std::get<v3d::material::Texture>(inputOf(trim, "emission_color"));
    BOOST_CHECK(shows.file.ends_with("cloth.png"));
    const auto light = [](float displayed) { return std::pow((displayed + 0.055F) / 1.055F, 2.4F); };
    BOOST_CHECK_SMALL(shows.bias.y - light(0.4F), 1e-5F);
    BOOST_CHECK_SMALL(shows.bias.y + shows.scale.y - light(0.5F), 1e-5F);
    BOOST_CHECK_SMALL(shows.bias.x + shows.scale.x - 1.0F, 1e-5F);
    const auto alpha = std::get<v3d::material::Texture>(inputOf(trim, "geometry_opacity"));
    BOOST_CHECK(alpha.channel == v3d::material::Texture::Channel::Alpha);
    BOOST_CHECK_EQUAL(alpha.scale.x, 0.5F);
    BOOST_CHECK(lookOf("glow").blended);
    BOOST_CHECK(lookOf("glow").preview.nodes.empty());
    BOOST_CHECK(std::holds_alternative<v3d::material::Constant>(inputOf(lookOf("glow"), "emission_color")));
    // the parts painted alike have one material
    BOOST_CHECK_EQUAL(lookOf("sleeve").material, lookOf("flag").material);
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
    BOOST_CHECK_MESSAGE(exported.notes.front().contains("does not blend slots glow, shade, mist"), exported.notes.front());
    BOOST_CHECK_MESSAGE(exported.notes.front().contains("The image of slots back, fist, badge, glow, shade, mist cannot be read"), exported.notes.front());
}

/**
 * A figure that nothing moves is written where it is, with no keys. Two figures have numbers and
 * parts of their own. The shear of a joint is noted only when something else hangs from it, since
 * the parts stand where the joint has them.
 **/
BOOST_AUTO_TEST_CASE(a_still_figure_has_no_keys) {
    v3d::editor::test::CutOut one("still");
    one.image("cloth.png", v3d::editor::test::plain(glm::u8vec4(30U, 60U, 250U, 255U)));
    one.root->pose({ .own = { .rotation = 30.0F, .shear = glm::vec2(0.0F, 20.0F) } });
    one.slot("only", *one.root, "cloth.png", {});
    const auto locate = [&one](const std::string& path) { return (one.project / path).generic_string(); };
    const Export exported = scene::exchange::exportScene(one.scene, {}, locate);
    BOOST_CHECK(exported.scene.channels.empty());
    BOOST_CHECK(meshOf(exported.scene, "only").pointKeys.empty());
    BOOST_CHECK_EQUAL(exported.scene.nodes.size(), 3U);
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
    BOOST_CHECK(!exported.notes.front().contains("gap"));
    write(exported, "written/still.usda");
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/still.usda");
    const std::map<std::string, pxr::UsdGeomMesh> meshes = meshesOf(stage);
    const scene::evaluation::Evaluation evaluation = one.scene.evaluate();
    const glm::vec3 corner(evaluation.placed(one.root->id()).world * glm::vec4(0.5F, 0.5F, 0.0F, 1.0F));
    BOOST_CHECK_SMALL(glm::distance(placesOf(meshes.at("only"), 0.0F)[2], corner), 1e-5F);

    const boost::shared_ptr<scene::item::Group> hat = boost::make_shared<scene::item::Group>();
    one.scene.add(hat);
    BOOST_REQUIRE(one.scene.parent(hat->id(), one.root->id()));
    const boost::shared_ptr<flat::Figure> other = boost::make_shared<flat::Figure>();
    one.scene.add(other);
    flat::Setup setup = one.figure->setup();
    const Joint root = one.joint("leg", other);
    const std::int64_t first = one.scene.nextDocumentId();
    one.scene.nextDocumentId(first + 2);
    setup.slots.front().id = first;
    setup.slots.front().joint = root->documentId();
    setup.attachments.front().id = first + 1;
    setup.attachments.front().slot = first;
    setup.skins = other->setup().skins;
    setup.skins.front().attachments = { first + 1 };
    const auto given = one.scene.setup(other->id(), setup);
    BOOST_REQUIRE_MESSAGE(given.has_value(), (given ? std::string() : given.error().reason));
    const Export both = scene::exchange::exportScene(one.scene, {}, locate);
    BOOST_REQUIRE_EQUAL(both.notes.size(), 3U);
    BOOST_CHECK_MESSAGE(both.notes.front().contains("root is sheared"), both.notes.front());
    std::vector<int> numbers;
    for (const interchange::Node& node : both.scene.nodes) {
        if (node.part) {
            numbers.push_back(node.part->figure);
        }
    }
    BOOST_CHECK(numbers == std::vector<int>({ 1, 2 }));
    // one paint is one material, though two figures wear it
    BOOST_CHECK_EQUAL(both.scene.looks.size(), 1U);
}

/**
 * A joint that is flattened on one side and comes out mirrored on the other carries its part all
 * the way, and turns it no way round between two frames.
 **/
BOOST_AUTO_TEST_CASE(a_joint_that_turns_inside_out_keeps_its_part) {
    v3d::editor::test::CutOut one("mirrored");
    one.image("cloth.png", v3d::editor::test::plain(glm::u8vec4(30U, 60U, 250U, 255U)));
    one.scene.timeline({ .rate = 24.0F, .start = 0, .end = 4 });
    one.slot("only", *one.root, "cloth.png", { .size = glm::vec2(1.0F, 2.0F) });
    BOOST_REQUIRE(one.scene.curve(one.root->id(), "scale.x", Curve({ { .frame = 0.0F, .value = 1.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 4.0F, .value = -1.0F, .interpolation = Curve::Interpolation::Linear } })));
    const Export exported = scene::exchange::exportScene(one.scene, {}, [&one](const std::string& path) { return (one.project / path).generic_string(); });
    BOOST_CHECK(keyed(exported.scene, "only", Path::Scale));
    BOOST_CHECK(!keyed(exported.scene, "only", Path::Rotation));
    write(exported, "written/mirrored.usda");
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/mirrored.usda");
    const std::map<std::string, pxr::UsdGeomMesh> meshes = meshesOf(stage);
    for (const float frame : { 0.0F, 1.0F, 2.0F, 3.0F, 4.0F }) {
        const glm::vec3 corner = placesOf(meshes.at("only"), frame)[2];
        BOOST_CHECK_SMALL(glm::distance(corner, glm::vec3(0.5F - (frame * 0.25F), 1.0F, 0.0F)), 1e-4F);
    }
}

/**
 * Blender shows each part of an exported stage where the editor has it, with its image.
 * blender_drawn.json is what read_exports.py recorded of written/blender_figure.usda, as
 * blender_figure.json beside a copy of itself.
 **/
BOOST_AUTO_TEST_CASE(blender_shows_the_parts_and_their_images) {
    const Moved figure("blender");
    write(figure.exported(), "written/blender_figure.usda");
    std::ifstream stream("fixtures/blender_drawn.json");
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    BOOST_REQUIRE(!text.empty());
    const boost::json::value parsed = boost::json::parse(text);
    const boost::json::value& read = parsed.at("blender_figure.usda");
    const std::map<std::string, std::string> images{ { "back", "paint" }, { "sleeve", "cloth" }, { "glove", "cloth" }, { "fist", "paint" }, { "trim", "cloth" },
        { "glow", "paint" }, { "shade", "paint" }, { "mist", "paint" } };
    for (const auto& [name, image] : images) {
        const std::string material(read.at("faces").at(name).as_array().front().as_string());
        const boost::json::value& inputs = read.at("materials").at(material);
        BOOST_TEST_CONTEXT(name) {
            BOOST_CHECK_EQUAL(std::string(inputs.at("Emission Color").as_string()), image);
            BOOST_CHECK_EQUAL(std::string(inputs.at("Alpha").as_string()), image);
            for (const int frame : { 0, 18, 24 }) {
                std::vector<glm::vec3> found;
                for (const boost::json::value& each : read.at("shapes").at(name).at("points").at(std::to_string(frame)).as_array()) {
                    found.emplace_back(each.at(0).to_number<float>(), each.at(1).to_number<float>(), each.at(2).to_number<float>());
                }
                BOOST_TEST_CONTEXT("frame " << frame) {
                    checkPlaces(found, figure.pointsAt(name, static_cast<float>(frame)));
                }
            }
        }
    }
    BOOST_CHECK(read.at("shapes").as_object().contains("badge"));
    BOOST_CHECK(read.at("shapes").as_object().contains("flag"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
