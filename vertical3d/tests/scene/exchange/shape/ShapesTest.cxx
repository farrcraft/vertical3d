/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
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
using interchange::Channel;
using interchange::test::blended;
using interchange::test::holding;
using interchange::test::placesAt;
using v3d::animation::Curve;

using Names = std::vector<std::string>;
using Points = std::vector<glm::vec3>;

constexpr float RATE = 24.0F;

/**
 * A file's scene put into the editor's, as an import does it.
 **/
struct Bench {
    explicit Bench(const interchange::Scene& file, double metres = 1.0) :
        made(scene::exchange::importScene(file, { .rate = RATE, .metres = metres })), import(held, made, "file") {
        import.redo();
    }

    boost::shared_ptr<scene::item::Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<scene::item::Mesh> found = scene::item::as<scene::item::Mesh>(held->named(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no mesh");
        return found;
    }

    /** The names of the deformers of a mesh item, in the order they run. **/
    Names deformers(const std::string& name) const {
        Names names;
        for (const deform::Deformer& each : mesh(name)->deformers().deformers()) {
            names.push_back(each.name);
        }
        return names;
    }

    float weight(const std::string& name, const std::string& deformer) const {
        const deform::Deformer* const found = mesh(name)->deformers().named(deformer);
        BOOST_REQUIRE_MESSAGE(found != nullptr, name << " has no " << deformer);
        return found->numbers.at(deform::Blend::WEIGHT);
    }

    /** The keys of a blend shape's weight, or none when no curve drives it. **/
    std::vector<Curve::Key> keys(const std::string& name, const std::string& deformer) const {
        const deform::Deformer* const found = mesh(name)->deformers().named(deformer);
        BOOST_REQUIRE_MESSAGE(found != nullptr, name << " has no " << deformer);
        const scene::Curves curves = held->curves(mesh(name)->id());
        const auto curve = curves.find(deform::Stack::path(found->id, deform::Blend::WEIGHT));
        return curve == curves.end() ? std::vector<Curve::Key>() : curve->second.keys();
    }

    /** Where each point of a mesh item is in the scene at a frame. **/
    Points shown(const std::string& name, float frame) const {
        const scene::evaluation::Evaluation evaluation = held->evaluate(frame);
        const glm::mat4 world = evaluation.placed(mesh(name)->id()).world;
        Points points = deform::pointsOf(*evaluation.shape(*mesh(name)).geometry);
        for (glm::vec3& point : points) {
            point = glm::vec3(world * glm::vec4(point, 1.0F));
        }
        return points;
    }

    boost::shared_ptr<scene::Scene> held = boost::make_shared<scene::Scene>();
    scene::exchange::Import made;
    v3d::editor::command::Import import;
};

/** The furthest any point of either list is from the nearest of the other. **/
float apart(const Points& one, const Points& other) {
    const auto furthest = [](const Points& from, const Points& to) {
        float most = 0.0F;
        for (const glm::vec3& point : from) {
            float least = std::numeric_limits<float>::max();
            for (const glm::vec3& each : to) {
                least = std::min(least, glm::distance(point, each));
            }
            most = std::max(most, least);
        }
        return most;
    };
    return std::max(furthest(one, other), furthest(other, one));
}

/** Check that a mesh is, on each of a file's 24 frames, where the file has it. **/
void checkShown(const Bench& bench, const interchange::Scene& file, const std::string& name, float scale = 1.0F) {
    for (int frame = 0; frame <= 24; frame++) {
        BOOST_TEST_CONTEXT(name << " on frame " << frame) {
            Points wanted = placesAt(file, name, static_cast<float>(frame) / RATE);
            for (glm::vec3& point : wanted) {
                point *= scale;
            }
            BOOST_CHECK_LE(apart(bench.shown(name, static_cast<float>(frame)), wanted), 1e-4F * scale);
        }
    }
}

interchange::Scene readFile(const std::string& path) {
    const interchange::Read read = path.ends_with(".usda") ? interchange::usd::read(path, {}) : interchange::gltf::read(path, {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return read->scene;
}

BOOST_AUTO_TEST_SUITE(import_shapes_test)

/**
 * A mesh with targets has a blend shape for each, with its node's weights and their keys. It is
 * where the file has it on every frame, for each kind of interpolation and in another unit. Two
 * nodes that hold one mesh are two items of one geometry, each with weights of its own.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_with_targets_moves_as_its_file_does) {
    const interchange::Scene file = interchange::test::deforming();
    for (const double metres : { 1.0, 0.01 }) {
        const Bench bench(file, metres);

        BOOST_CHECK(bench.made.notes.empty());
        for (const std::string name : { "Face", "Head", "First", "Second" }) {
            BOOST_CHECK((bench.deformers(name) == Names{ "Smile", "Frown" }));
            checkShown(bench, file, name, static_cast<float>(1.0 / metres));
        }
        BOOST_CHECK(bench.mesh("First")->geometry() == bench.mesh("Second")->geometry());
        BOOST_CHECK((deform::targetsOf(bench.mesh("Face")->geometry()->attributes()) == Names{ "Smile", "Frown" }));
        BOOST_CHECK_EQUAL(bench.weight("Face", "Smile"), 0.25F);
        BOOST_CHECK_EQUAL(bench.weight("Second", "Frown"), 0.75F);
        BOOST_CHECK(bench.keys("Second", "Frown").empty());
        BOOST_REQUIRE_EQUAL(bench.keys("Face", "Smile").size(), 3U);
        BOOST_CHECK(bench.keys("Face", "Smile")[1].interpolation == Curve::Interpolation::Linear);
        BOOST_CHECK(bench.keys("Head", "Smile")[1].interpolation == Curve::Interpolation::Step);
        BOOST_CHECK(bench.keys("First", "Smile")[1].interpolation == Curve::Interpolation::Bezier);
    }
}

/**
 * The blend shapes of a mesh that wears a skin run before it, as a file plays them.
 **/
BOOST_AUTO_TEST_CASE(blend_shapes_run_before_the_skin) {
    interchange::Scene file = interchange::test::following();
    file.meshes[0].targets[1].name = "Skin";
    const Bench bench(file);

    BOOST_CHECK(bench.made.notes.empty());
    BOOST_CHECK((bench.deformers("Body") == Names{ "Smile", "Skin", "Skin.001" }));
    BOOST_CHECK(bench.mesh("Body")->deformers().deformers()[2].kind->binds());
    checkShown(bench, file, "Body");
}

/**
 * Undoing an import with blend shapes takes them out, and redoing it brings back the same ones,
 * with their curves.
 **/
BOOST_AUTO_TEST_CASE(an_import_with_blend_shapes_is_one_change) {
    const interchange::Scene file = interchange::test::following();
    Bench bench(file);
    const deform::Stack stack = bench.mesh("Body")->deformers();
    const std::int64_t next = bench.held->nextDocumentId();

    bench.import.undo();
    BOOST_CHECK_EQUAL(bench.held->count(), 0U);
    bench.import.redo();

    BOOST_CHECK(bench.mesh("Body")->deformers() == stack);
    BOOST_CHECK_EQUAL(bench.held->nextDocumentId(), next);
    BOOST_CHECK_EQUAL(bench.keys("Body", "Frown").size(), 3U);
    checkShown(bench, file, "Body");
}

/**
 * Points in one place that a target moves apart stay apart, and those it moves alike are one. The
 * mesh is a mouth of two squares that has a point of its own for each corner, whose target opens
 * the upper half of the edge they share.
 **/
BOOST_AUTO_TEST_CASE(a_target_can_part_points_in_one_place) {
    interchange::Mesh mouth;
    mouth.name = "Mouth";
    mouth.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F },
        { 1.0F, 0.0F, 0.0F }, { 2.0F, 0.0F, 0.0F }, { 2.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F } };
    mouth.counts = { 4, 4 };
    mouth.indices = { 0, 1, 2, 3, 4, 5, 6, 7 };
    mouth.targets = { { .name = "Open", .points = Points(8, glm::vec3(0.0F)) } };
    mouth.targets[0].points[7] = glm::vec3(0.5F, 0.0F, 0.0F);
    interchange::Scene file;
    file.meshes = { mouth };
    file.nodes = { holding("Mouth", 0, { 1.0F }, 0.0F) };

    const Bench bench(file);

    BOOST_CHECK(bench.made.notes.empty());
    BOOST_CHECK_EQUAL(bench.mesh("Mouth")->geometry()->vertexCount(), 7U);
    BOOST_CHECK_LE(apart(bench.shown("Mouth", 0.0F), placesAt(file, "Mouth", 0.0F)), 0.0F);
}

/**
 * Blender's shape keys come in from each format as blend shapes, with a curve on the one that was
 * keyed alone, though the file keys both.
 **/
BOOST_AUTO_TEST_CASE(blenders_shape_keys_are_blend_shapes) {
    for (const std::string name : { "shapes.glb", "shapes.usda" }) {
        BOOST_TEST_CONTEXT(name) {
            const interchange::Scene file = readFile((boost::filesystem::path(V3D_INTERCHANGE_DATA) / name).string());
            const Bench bench(file);

            BOOST_CHECK(bench.made.notes.empty());
            BOOST_CHECK((bench.deformers("Face") == Names{ "Smile", "Frown" }));
            BOOST_CHECK_EQUAL(bench.mesh("Face")->geometry()->vertexCount(), 4U);
            BOOST_CHECK_EQUAL(bench.mesh("Face")->geometry()->faceCount(), 1U);
            BOOST_CHECK_GE(bench.keys("Face", "Smile").size(), 2U);
            BOOST_CHECK(bench.keys("Face", "Frown").empty());
            BOOST_CHECK_CLOSE(bench.weight("Face", "Frown"), 0.5F, 0.01F);
            BOOST_CHECK(bench.mesh("Flag")->deformers().empty());
            checkShown(bench, file, "Face");
        }
    }
}

/**
 * What the editor exports of two blend shapes comes back as it was from each format, in a scene in
 * centimetres. That is the names, the offsets, the weights, and the keys of the one that has them.
 **/
BOOST_AUTO_TEST_CASE(two_blend_shapes_go_through_each_file) {
    interchange::Scene start = interchange::test::deforming();
    start.nodes.resize(1);
    start.meshes.resize(1);
    start.weightKeys.resize(1);
    start.weightKeys[0].values = { 0.0F, 0.5F, 1.0F, 0.5F, 0.25F, 0.5F };
    const Bench before(start, 0.01);
    before.held->timeline({ .rate = RATE, .start = 0, .end = 24, .frame = 0 });
    before.held->length(scene::Length::Centimetre);
    boost::filesystem::create_directories("written");

    for (const bool gltf : { true, false }) {
        BOOST_TEST_CONTEXT((gltf ? "glTF" : "USD")) {
            const scene::exchange::Export exported = scene::exchange::exportScene(*before.held,
                { .motion = gltf ? scene::exchange::Baking::Motion::Targets : scene::exchange::Baking::Motion::Points });
            BOOST_CHECK(exported.notes.empty() && exported.baked.empty());
            const std::string path = gltf ? "written/blended.glb" : "written/blended.usda";
            const auto written = gltf ? interchange::gltf::write(exported.scene, path) : interchange::usd::write(exported.scene, path, 0.01);
            BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
            const Bench after(readFile(path), 0.01);

            BOOST_CHECK((after.deformers("Face") == Names{ "Smile", "Frown" }));
            // a stage has no weight at rest beside the keyed ones, so it is read at the start time
            BOOST_CHECK_EQUAL(after.weight("Face", "Smile"), gltf ? 0.25F : 0.0F);
            BOOST_CHECK_EQUAL(after.weight("Face", "Frown"), 0.5F);
            BOOST_CHECK(after.keys("Face", "Frown").empty());
            // USD has a sample on each frame
            BOOST_CHECK_EQUAL(after.keys("Face", "Smile").size(), gltf ? 3U : 25U);
            BOOST_CHECK_EQUAL(after.mesh("Face")->geometry()->vertexCount(), 6U);
            BOOST_CHECK_EQUAL(after.mesh("Face")->geometry()->faceCount(), 2U);
            for (int frame = 0; frame <= 24; frame++) {
                BOOST_CHECK_LE(apart(after.shown("Face", static_cast<float>(frame)), before.shown("Face", static_cast<float>(frame))), 0.001F);
            }
        }
    }
}

/**
 * What no blend shape can hold has a note. That is a target without an offset for each point, a
 * weight past the range, and keys that do not match the targets. An attribute with a target's name
 * has one too.
 **/
BOOST_AUTO_TEST_CASE(what_no_blend_shape_can_hold_is_noted) {
    interchange::Scene file;
    file.meshes = { blended("FaceMesh"), blended("HeadMesh") };
    file.meshes[0].targets[0].points.pop_back();
    file.meshes[1].others.emplace_back(interchange::mesh::Attribute<glm::vec3>{ .name = "target.Smile", .domain = interchange::mesh::Domain::Point,
        .values = Points(6, glm::vec3(1.0F)) });
    file.nodes = { holding("Face", 0, { 0.5F, 20.0F }, 0.0F), holding("Head", 1, { 0.5F, 0.25F }, 3.0F) };
    file.weightKeys = { interchange::test::keysOf(1, Channel::Interpolation::Linear) };
    file.weightKeys[0].values.pop_back();

    const Bench bench(file);

    BOOST_REQUIRE_EQUAL(bench.made.notes.size(), 4U);
    BOOST_CHECK_EQUAL(bench.made.notes[0], "target Smile of mesh FaceMesh is left out, because it does not hold one offset for each point");
    BOOST_CHECK(bench.made.notes[1].starts_with("attribute target.Smile of mesh HeadMesh"));
    BOOST_CHECK_EQUAL(bench.made.notes[2], "node Face has a weight that is not from -10 to 10, so it is held within them");
    BOOST_CHECK_EQUAL(bench.made.notes[3], "the keyed weights of node Head do not match its mesh's targets, so they are left out");
    BOOST_CHECK((bench.deformers("Face") == Names{ "Frown" }));
    BOOST_CHECK_EQUAL(bench.weight("Face", "Frown"), 10.0F);
    BOOST_CHECK((bench.deformers("Head") == Names{ "Smile", "Frown" }));
    BOOST_CHECK_EQUAL(bench.weight("Head", "Smile"), 0.5F);
    BOOST_CHECK(bench.keys("Head", "Smile").empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
