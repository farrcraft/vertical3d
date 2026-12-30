/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Arms.h>
#include <vertical3d/tests/support/Deformers.h>

#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace deform = v3d::editor::scene::deform;
namespace interchange = v3d::interchange;
using deform::Skinning;
using deform::Stack;
using interchange::test::checkNear;
using interchange::test::placesAt;
using scene::exchange::Baking;
using scene::exchange::Export;
using scene::exchange::exportScene;
using v3d::animation::Curve;
using v3d::editor::test::Bow;
using v3d::editor::test::Turn;

using Points = std::vector<glm::vec3>;
using Keys = std::vector<std::pair<float, float>>;

constexpr float RATE = 24.0F;
constexpr float ROUNDING = 1e-4F;
constexpr std::int64_t FIX = 101;
constexpr std::int64_t BULGE = 102;

/**
 * The strip of arms(), whose right joint turns over frames 1 to 11, with two blend shapes that can
 * run after its skin. Fix moves the two points in the middle, and Bulge those at the right end. Fix
 * has its greatest weight at frame 5, and Bulge has it at frame 11. Each is at zero where the other
 * is greatest.
 **/
struct Bench {
    Bench() {
        held->timeline({ .rate = RATE, .start = 0, .end = 24, .frame = 0 });
        drive("arm.R", "rotation.x", { { 1.0F, 0.0F }, { 11.0F, 100.0F } });
        drive("arm.R", "rotation.z", { { 1.0F, 0.0F }, { 11.0F, 40.0F } });
        target("Fix", 2.0F, glm::vec3(0.0F, 0.1F, 0.3F));
        target("Bulge", 4.0F, glm::vec3(0.25F, 0.0F, 0.2F));
    }

    /** Give the strip a target that moves its points at one place along x. **/
    void target(const std::string& name, float x, const glm::vec3& by) const {
        deform::PerPoint offsets = deform::pointsOf(*mesh->geometry());
        for (glm::vec3& offset : offsets) {
            offset = offset.x == x ? by : glm::vec3(0.0F);
        }
        BOOST_REQUIRE(deform::addTarget(mesh->geometry().get(), name, offsets).has_value());
        mesh->geometry()->touch();
    }

    void drive(const std::string& item, const std::string& path, const Keys& values) const {
        std::vector<Curve::Key> keys;
        keys.reserve(values.size());
        for (const auto& [frame, value] : values) {
            keys.push_back({ .frame = frame, .value = value, .interpolation = Curve::Interpolation::Linear });
        }
        BOOST_REQUIRE(held->curve(held->named(item)->id(), path, Curve(keys)));
    }

    /** Put a deformer at the end of the strip's, or at a place among them. **/
    void bend(const deform::Deformer& deformer, std::size_t place = 100) const {
        Stack stack = mesh->deformers();
        stack.add(deformer);
        stack.move(deformer.id, place);
        BOOST_REQUIRE(held->deformers(mesh->id(), stack));
    }

    void blend(std::int64_t id, const std::string& target, float weight = 0.0F) const {
        bend({ .id = id, .name = target + " " + std::to_string(id), .kind = held->kinds().named(deform::Blend::NAME),
            .numbers = { { deform::Blend::WEIGHT, weight } }, .target = target });
    }

    void weigh(std::int64_t id, const Keys& values) const {
        drive("Arms", Stack::path(id, deform::Blend::WEIGHT), values);
    }

    /** Put both blend shapes after the skin, with their keys. **/
    void correct() const {
        blend(FIX, "Fix");
        blend(BULGE, "Bulge");
        weigh(FIX, { { 1.0F, 0.0F }, { 5.0F, 1.0F }, { 9.0F, 0.0F }, { 11.0F, 0.0F } });
        weigh(BULGE, { { 1.0F, 0.0F }, { 7.0F, 0.0F }, { 11.0F, -0.5F } });
    }

    void method(Skinning::Method method) const {
        Stack stack = mesh->deformers();
        const deform::Deformer skin = stack.deformers().front();
        Skinning skinning = skin.skinning;
        skinning.method = method;
        BOOST_REQUIRE(stack.follow(skin.id, skinning));
        BOOST_REQUIRE(held->deformers(mesh->id(), stack));
    }

    /** Where the strip's points are in the scene at a frame. **/
    Points shown(float frame) const {
        const scene::evaluation::Evaluation evaluation = held->evaluate(frame);
        const glm::mat4 world = evaluation.placed(mesh->id()).world;
        Points points = deform::pointsOf(*evaluation.shape(*mesh).geometry);
        for (glm::vec3& point : points) {
            point = glm::vec3(world * glm::vec4(point, 1.0F));
        }
        return points;
    }

    boost::shared_ptr<scene::Scene> held = boost::make_shared<scene::Scene>();
    boost::shared_ptr<scene::item::Mesh> mesh = v3d::editor::test::arms(held);
};

const Baking GLTF{ .motion = Baking::Motion::Targets };
const Baking USD{ .motion = Baking::Motion::Points };

/** The furthest any point is from the one of the same number. **/
float apart(const Points& one, const Points& other) {
    BOOST_REQUIRE_EQUAL(one.size(), other.size());
    float most = 0.0F;
    for (std::size_t point = 0; point < one.size(); point++) {
        most = std::max(most, glm::distance(one[point], other[point]));
    }
    return most;
}

/** How far a reader puts the strip from where the editor shows it at a frame. **/
float off(const Bench& bench, const interchange::Scene& file, float frame) {
    return apart(placesAt(file, "Arms", frame / RATE), bench.shown(frame));
}

/** The furthest it is on any frame that the strip moves over. **/
float furthest(const Bench& bench, const interchange::Scene& file) {
    float most = 0.0F;
    for (int frame = 1; frame <= 11; frame++) {
        most = std::max(most, off(bench, file, static_cast<float>(frame)));
    }
    return most;
}

/** What the note of a distance ends with. **/
std::string atMost(float distance) {
    return std::format(". A point is at most {:.3g} m from where the editor shows it", distance);
}

std::vector<std::string> targetsOf(const interchange::Mesh& mesh) {
    std::vector<std::string> names;
    std::ranges::transform(mesh.targets, std::back_inserter(names), &interchange::mesh::Target::name);
    return names;
}

/** Whether the strip of a scene wears a skin. **/
bool skinned(const interchange::Scene& file) {
    return file.nodes[interchange::test::nodeCalled(file, "Arms")].skin.has_value();
}

BOOST_AUTO_TEST_SUITE(beneath_test)

/**
 * Two blend shapes after a skin are written beneath it, each under its target's name with its own
 * keys, and the skin is kept. Each is exact at the frame of its greatest weight, one of them below
 * zero, and not between them. The one note gives the furthest a point is on any frame.
 **/
BOOST_AUTO_TEST_CASE(shapes_after_a_skin_are_each_exact_at_their_own_frame) {
    for (const Baking& each : { GLTF, USD }) {
        const Bench bench;
        bench.correct();
        const scene::Scene::Revision before = bench.held->revision();

        const Export exported = exportScene(*bench.held, each);

        BOOST_CHECK(bench.held->revision() == before);
        BOOST_CHECK(exported.baked.empty());
        BOOST_CHECK(skinned(exported.scene));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        BOOST_CHECK((targetsOf(exported.scene.meshes[0]) == std::vector<std::string>{ "Fix", "Bulge" }));
        BOOST_CHECK_LE(off(bench, exported.scene, 5.0F), ROUNDING);
        BOOST_CHECK_LE(off(bench, exported.scene, 11.0F), ROUNDING);
        const float most = furthest(bench, exported.scene);
        BOOST_CHECK_GT(most, 0.01F);
        BOOST_CHECK((exported.notes == std::vector<std::string>{ "blend shapes Fix 101, Bulge 102 of mesh Arms run after skin Skin, and are written beneath it, "
            "where the format plays blend shapes" + atMost(most) }));
    }
}

/**
 * A dual quaternion skin turns a shape back through itself in USD, and through the linear skin it
 * is written as in glTF. One distance is then given for both.
 **/
BOOST_AUTO_TEST_CASE(a_shape_is_turned_back_through_the_skin_the_file_holds) {
    const Bench bench;
    bench.method(Skinning::Method::DualQuaternion);
    const interchange::Scene bare = exportScene(*bench.held, GLTF).scene;
    const Points without = bench.shown(5.0F);
    bench.correct();

    const Export usd = exportScene(*bench.held, USD);
    BOOST_CHECK_EQUAL(usd.notes.size(), 1U);
    const Export gltf = exportScene(*bench.held, GLTF);
    BOOST_REQUIRE_EQUAL(gltf.notes.size(), 2U);
    BOOST_CHECK(gltf.notes[0].ends_with("so it is written as a linear skin"));
    BOOST_CHECK(gltf.notes[1].ends_with(atMost(furthest(bench, gltf.scene))));

    // the shape adds to the linear skin what it adds to the editor's own
    const Points wanted = bench.shown(5.0F);
    const Points linear = placesAt(bare, "Arms", 5.0F / RATE);
    const Points found = placesAt(gltf.scene, "Arms", 5.0F / RATE);
    for (std::size_t point = 0; point < wanted.size(); point++) {
        checkNear(found[point] - linear[point], wanted[point] - without[point]);
    }
}

/**
 * OpenUSD's own BakeSkinning shows the strip where the editor does, by either method: one shape
 * carried through a bend that does not move, a skin, and one shape after it at its greatest weight.
 **/
BOOST_AUTO_TEST_CASE(openusd_plays_the_shapes_as_the_editor_does) {
    boost::filesystem::create_directories("written");
    for (const Skinning::Method method : Skinning::METHODS) {
        const Bench bench;
        bench.method(method);
        bench.target("Under", 4.0F, glm::vec3(0.0F, 0.0F, 0.5F));
        bench.blend(103, "Under");
        bench.weigh(103, { { 1.0F, 0.0F }, { 11.0F, 1.0F } });
        bench.bend({ .id = 104, .name = "Bow", .kind = boost::make_shared<Bow>(), .numbers = { { "amount", 0.4F } } }, 0);
        Stack stack = bench.mesh->deformers();
        stack.move(103, 0);
        BOOST_REQUIRE(bench.held->deformers(bench.mesh->id(), stack));
        bench.correct();

        const Export exported = exportScene(*bench.held, USD);
        BOOST_CHECK((exported.baked == std::vector<std::string>{ "deformer Bow of mesh Arms is baked into its points" }));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        BOOST_CHECK((targetsOf(exported.scene.meshes[0]) == std::vector<std::string>{ "Under", "Fix", "Bulge" }));
        // the glTF validator checks this one
        const auto gltf = interchange::gltf::write(exportScene(*bench.held, GLTF).scene, "written/beneath_" + std::string(deform::name(method)) + ".glb");
        BOOST_CHECK(gltf.has_value() && gltf->empty());
        const std::string path = "written/beneath_" + std::string(deform::name(method)) + ".usda";
        const auto written = interchange::usd::write(exported.scene, path, 1.0);
        BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));

        const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
        BOOST_REQUIRE(stage);
        BOOST_REQUIRE(pxr::UsdSkelBakeSkinning(stage->Traverse()));
        const pxr::UsdPrimRange prims = stage->Traverse();
        const auto prim = std::ranges::find_if(prims, [](const pxr::UsdPrim& each) { return each.IsA<pxr::UsdGeomMesh>(); });
        BOOST_REQUIRE(prim != prims.end());
        const pxr::UsdGeomMesh mesh(*prim);
        for (const float frame : { 5.0F, 11.0F }) {
            BOOST_TEST_CONTEXT(path << " on frame " << frame) {
                pxr::VtArray<pxr::GfVec3f> baked;
                BOOST_REQUIRE(mesh.GetPointsAttr().Get(&baked, pxr::UsdTimeCode(frame)));
                const pxr::GfMatrix4d place = mesh.ComputeLocalToWorldTransform(pxr::UsdTimeCode(frame));
                const Points shown = bench.shown(frame);
                BOOST_REQUIRE_EQUAL(baked.size(), shown.size());
                for (std::size_t point = 0; point < shown.size(); point++) {
                    const pxr::GfVec3f found(place.Transform(baked[point]));
                    checkNear(glm::vec3(found[0], found[1], found[2]), shown[point]);
                }
            }
        }
    }
}

/**
 * Over a joint scaled to nothing, an offset of a point wholly in it is lost, and the note counts
 * it. A point half in it has twice the offset, and one that is not in it keeps its own.
 **/
BOOST_AUTO_TEST_CASE(what_a_skin_flattens_is_left_out_of_a_shape) {
    const Bench bench;
    for (const char* const path : { "rotation.x", "rotation.z" }) {
        BOOST_REQUIRE(bench.held->curve(bench.held->named("arm.R")->id(), path, Curve()));
    }
    bench.held->named("arm.R")->scale(glm::vec3(0.0F));
    const glm::vec3 by(0.0F, 0.0F, 0.75F);
    const deform::PerPoint all(bench.mesh->geometry()->vertexCount(), by);
    BOOST_REQUIRE(deform::addTarget(bench.mesh->geometry().get(), "All", all).has_value());
    bench.blend(FIX, "All", 1.0F);

    for (const Baking& each : { GLTF, USD }) {
        const Export exported = exportScene(*bench.held, each);

        BOOST_CHECK(skinned(exported.scene));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes[0].targets.size(), 1U);
        const interchange::Mesh& mesh = exported.scene.meshes[0];
        for (std::size_t point = 0; point < mesh.points.size(); point++) {
            const float x = mesh.points[point].x;
            const float kept = x == 2.0F ? 2.0F : 1.0F;
            checkNear(mesh.targets[0].points[point], x > 2.0F ? glm::vec3(0.0F) : by * kept);
        }
        BOOST_REQUIRE_EQUAL(exported.notes.size(), 1U);
        BOOST_CHECK(exported.notes[0].starts_with("blend shape All 101 of mesh Arms runs after skin Skin, and is written beneath it"));
        BOOST_CHECK(exported.notes[0].ends_with(atMost(0.75F)));
    }

    // squashed to less than a quarter is flat, and to more is not
    for (const float size : { 0.2F, 0.3F }) {
        bench.held->named("arm.R")->scale(glm::vec3(size));
        const interchange::Mesh mesh = exportScene(*bench.held, GLTF).scene.meshes[0];
        const auto end = static_cast<std::size_t>(std::ranges::find(mesh.points, 4.0F, &glm::vec3::x) - mesh.points.begin());
        BOOST_REQUIRE_LT(end, mesh.points.size());
        checkNear(mesh.targets[0].points[end], size < 0.25F ? glm::vec3(0.0F) : by / size);
    }
}

/**
 * One target that three blend shapes add, one of them beneath the skin, is three targets. The one
 * beneath keeps its offsets. Each after the skin is turned back at a frame of its own, the first
 * frame for one whose weight is never above zero.
 **/
BOOST_AUTO_TEST_CASE(one_target_is_turned_back_for_each_shape_that_adds_it) {
    const Bench bench;
    bench.blend(103, "Bulge", 0.0F);
    Stack stack = bench.mesh->deformers();
    stack.move(103, 0);
    BOOST_REQUIRE(bench.held->deformers(bench.mesh->id(), stack));
    bench.blend(104, "Bulge");
    bench.blend(105, "Bulge");
    bench.weigh(104, { { 1.0F, 0.0F }, { 11.0F, 1.0F } });

    const interchange::Mesh mesh = exportScene(*bench.held, GLTF).scene.meshes[0];

    BOOST_CHECK((targetsOf(mesh) == std::vector<std::string>{ "Bulge", "Bulge.001", "Bulge.002" }));
    const auto end = static_cast<std::size_t>(std::ranges::find(mesh.points, 4.0F, &glm::vec3::x) - mesh.points.begin());
    BOOST_REQUIRE_LT(end, mesh.points.size());
    checkNear(mesh.targets[0].points[end], glm::vec3(0.25F, 0.0F, 0.2F));
    BOOST_CHECK_GT(glm::distance(mesh.targets[1].points[end], mesh.targets[0].points[end]), 0.1F);
    checkNear(mesh.targets[2].points[end], mesh.targets[0].points[end]);
}

/**
 * Over a bend that moves beneath the skin, glTF keeps the skin with the shapes beside the fitted
 * targets. The note's distance has the fit in it. USD has no place for a skin there, so everything
 * is baked and there is no note.
 **/
BOOST_AUTO_TEST_CASE(shapes_over_a_moving_bend_and_a_skin_are_kept_in_gltf_alone) {
    const Bench bench;
    bench.bend({ .id = 104, .name = "Turn", .kind = boost::make_shared<Turn>(), .numbers = { { "angle", 0.0F } } }, 0);
    bench.drive("Arms", Stack::path(104, "angle"), { { 1.0F, 0.0F }, { 11.0F, 30.0F } });
    bench.correct();

    const Export gltf = exportScene(*bench.held, GLTF);
    BOOST_CHECK_EQUAL(gltf.baked.size(), 1U);
    BOOST_CHECK(skinned(gltf.scene));
    BOOST_CHECK_EQUAL(targetsOf(gltf.scene.meshes[0])[0], "Fix");
    BOOST_CHECK_EQUAL(targetsOf(gltf.scene.meshes[0])[1], "Bulge");
    BOOST_CHECK_LE(off(bench, gltf.scene, 5.0F), 0.01F);
    BOOST_REQUIRE_EQUAL(gltf.notes.size(), 1U);
    BOOST_CHECK(gltf.notes[0].ends_with(atMost(furthest(bench, gltf.scene))));

    const Export usd = exportScene(*bench.held, USD);
    BOOST_CHECK_EQUAL(usd.baked.size(), 4U);
    BOOST_CHECK(usd.notes.empty());
    BOOST_CHECK(!skinned(usd.scene));
    BOOST_CHECK(usd.scene.meshes[0].targets.empty());
}

/**
 * A blend shape whose target the geometry does not have moves nothing, so it is neither written nor
 * noted, after a skin or alone.
 **/
BOOST_AUTO_TEST_CASE(a_blend_shape_with_no_target_is_not_written) {
    const Bench bench;
    bench.blend(FIX, "Gone", 1.0F);
    const Export after = exportScene(*bench.held, GLTF);
    BOOST_CHECK(after.notes.empty() && after.baked.empty());
    BOOST_CHECK(skinned(after.scene));
    BOOST_CHECK(after.scene.meshes[0].targets.empty());

    Stack stack = bench.mesh->deformers();
    BOOST_REQUIRE(stack.remove(stack.deformers().front().id));
    BOOST_REQUIRE(bench.held->deformers(bench.mesh->id(), stack));
    const Export alone = exportScene(*bench.held, GLTF);
    BOOST_CHECK(alone.notes.empty() && alone.baked.empty());
    BOOST_CHECK(alone.scene.meshes[0].targets.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
