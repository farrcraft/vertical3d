/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/Node.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace interchange = v3d::interchange;
using interchange::test::nodeCalled;
using interchange::test::placesAt;
using interchange::test::standing;
using scene::deform::Skinning;
using scene::deform::Stack;
using scene::exchange::Baking;
using scene::exchange::Export;
using scene::exchange::exportScene;
using scene::item::Joint;
using v3d::animation::Curve;
using v3d::editor::test::Blend;
using v3d::editor::test::Bow;
using v3d::editor::test::Turn;

using Points = std::vector<glm::vec3>;
using Keys = std::vector<std::pair<float, float>>;

constexpr float RATE = 24.0F;
constexpr float ROUNDING = 1e-4F;
/** How far a baked point may be off: a 2,000th of a cube two across, from corner to corner. **/
constexpr float REACH = 3.4642F / 2000.0F;

const auto BLENDS = [](const scene::deform::Kind& kind) { return kind.name() == "blend"; };

/**
 * A cube two across that two joints bend. Lower holds the bottom and has a quarter of the top, and
 * Upper, a joint above it that turns from frame 1 to 11, has the rest. The rig they are beneath is
 * moved and scaled, and so is the cube, which is beneath it too.
 **/
struct Bench {
    Bench() {
        // a stage holds the keys on the timeline's frames alone, and the cases key frame 0
        held->timeline({ .rate = RATE, .start = 0, .end = 24, .frame = 0 });
        rig->name("Rig");
        lower->name("Lower");
        upper->name("Upper");
        body->name("Body");
        held->add(rig);
        held->add(lower);
        held->add(upper);
        held->add(body);
        BOOST_REQUIRE(held->parent(lower->id(), rig->id()));
        BOOST_REQUIRE(held->parent(upper->id(), lower->id()));
        BOOST_REQUIRE(held->parent(body->id(), rig->id()));
        rig->translation(glm::vec3(3.0F, 0.0F, 1.0F));
        rig->scale(glm::vec3(0.5F));
        body->translation(glm::vec3(0.0F, 1.0F, 0.0F));
        upper->translation(glm::vec3(0.0F, 1.0F, 0.0F));

        v3d::brep::BRep& geometry = *body->geometry();
        for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
            geometry.vertex(vertex)->point(glm::sign(geometry.vertex(vertex)->point()));
        }
        std::vector<v3d::brep::Index> top;
        std::vector<v3d::brep::Index> bottom;
        for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
            (geometry.vertex(vertex)->point().y > 0.0F ? top : bottom).push_back(vertex);
        }
        BOOST_REQUIRE(v3d::brep::weight::addGroup(geometry, "Low").has_value());
        BOOST_REQUIRE(v3d::brep::weight::addGroup(geometry, "High").has_value());
        BOOST_REQUIRE(v3d::brep::weight::set(geometry, bottom, 0, 1.0F, {}).has_value());
        BOOST_REQUIRE(v3d::brep::weight::set(geometry, top, 0, 0.25F, {}).has_value());
        BOOST_REQUIRE(v3d::brep::weight::set(geometry, top, 1, 0.75F, {}).has_value());
        geometry.touch();
    }

    /** The binds of the cube to its joints, as they all stand on frame 0 with no key. **/
    Skinning binding(Skinning::Method method = Skinning::Method::Linear) const {
        const scene::evaluation::Evaluation evaluation = held->evaluate(0.0F);
        const auto into = [&](const boost::shared_ptr<Joint>& joint) {
            return glm::inverse(evaluation.placed(joint->id()).world) * evaluation.placed(body->id()).world;
        };
        return { .method = method, .binds = { { .group = "Low", .joint = lower->documentId(), .matrix = into(lower) },
            { .group = "High", .joint = upper->documentId(), .matrix = into(upper) } } };
    }

    /** Put a deformer after the cube's others. **/
    void bend(const scene::deform::Deformer& deformer) {
        Stack stack = body->deformers();
        stack.add(deformer);
        BOOST_REQUIRE(held->deformers(body->id(), stack));
    }

    template <typename Kind>
    void bend(std::int64_t id, const std::string& name, const std::string& setting, float value) {
        bend({ .id = id, .name = name, .kind = boost::make_shared<Kind>(), .numbers = { { setting, value } } });
    }

    void skin(std::int64_t id, const std::string& name, const Skinning& skinning) {
        bend({ .id = id, .name = name, .kind = held->kinds().named("skin"), .skinning = skinning });
    }

    void drive(const boost::shared_ptr<scene::item::Item>& item, const std::string& path, const Keys& values) {
        std::vector<Curve::Key> keys;
        keys.reserve(values.size());
        for (const auto& [frame, value] : values) {
            keys.push_back({ .frame = frame, .value = value });
        }
        BOOST_REQUIRE(held->curve(item->id(), path, Curve(keys)));
    }

    /** Turn the upper joint, and move the rig over more frames than that. **/
    void play() {
        drive(upper, "rotation.x", { { 1.0F, 0.0F }, { 11.0F, 80.0F } });
        drive(rig, "translation.x", { { 0.0F, 3.0F }, { 14.0F, 5.0F } });
    }

    boost::shared_ptr<scene::Scene> held = boost::make_shared<scene::Scene>();
    boost::shared_ptr<scene::item::Group> rig = boost::make_shared<scene::item::Group>();
    boost::shared_ptr<Joint> lower = boost::make_shared<Joint>();
    boost::shared_ptr<Joint> upper = boost::make_shared<Joint>();
    boost::shared_ptr<scene::item::Mesh> body = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
};

/** How glTF is written, and how USD is. **/
Baking asTargets() {
    return { .motion = Baking::Motion::Targets, .blends = BLENDS };
}

Baking asPoints() {
    return { .motion = Baking::Motion::Points, .blends = BLENDS };
}

/** Where the points of a mesh item are in a scene at a frame. **/
Points shown(const scene::Scene& held, const std::string& name, float frame) {
    const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(held.named(name));
    BOOST_REQUIRE(mesh);
    const scene::evaluation::Evaluation evaluation = held.evaluate(frame);
    const boost::shared_ptr<const v3d::brep::BRep> geometry = evaluation.shape(*mesh).geometry;
    const glm::mat4 world = evaluation.placed(mesh->id()).world;
    Points points;
    for (v3d::brep::Index point = 0; point < geometry->vertexCount(); point++) {
        points.emplace_back(world * glm::vec4(geometry->vertex(point)->point(), 1.0F));
    }
    return points;
}

/** Where a reader puts the points of a node's mesh at a frame. **/
Points played(const interchange::Scene& file, const std::string& name, float frame) {
    const std::size_t node = nodeCalled(file, name);
    const std::vector<interchange::mesh::PointKey>& keys = file.meshes[*file.nodes[node].mesh].pointKeys;
    if (keys.empty()) {
        return placesAt(file, name, frame / RATE);
    }
    // the first key holds before it, and the last after it
    const auto key = std::ranges::find_if(keys, [frame](const interchange::mesh::PointKey& each) { return each.time * RATE > frame - 0.01F; });
    Points points = (key == keys.end() ? keys.back() : *key).points;
    for (glm::vec3& point : points) {
        point = glm::vec3(standing(node, file, frame / RATE) * glm::vec4(point, 1.0F));
    }
    return points;
}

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

/** Check that the cube of an exported scene plays as the editor shows it on every frame. **/
void checkPlayed(const Bench& bench, const interchange::Scene& file, float within) {
    for (int frame = 0; frame <= 14; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            BOOST_CHECK_LE(apart(played(file, "Body", static_cast<float>(frame)), shown(*bench.held, "Body", static_cast<float>(frame))), within);
        }
    }
}

/** Write a scene to a file of a format's, check nothing more is left out, and read it back. **/
interchange::Scene throughFile(const interchange::Scene& written, const Baking& baking, const std::string& name, double metres = 1.0) {
    boost::filesystem::create_directories("written");
    const bool gltf = baking.motion == Baking::Motion::Targets;
    const std::string path = "written/" + name + (gltf ? ".glb" : ".usda");
    const auto notes = gltf ? interchange::gltf::write(written, path) : interchange::usd::write(written, path, metres);
    BOOST_REQUIRE_MESSAGE(notes, (notes ? std::string() : notes.error().describe()));
    BOOST_CHECK(notes->empty());
    const interchange::Read read = gltf ? interchange::gltf::read(path, {}) : interchange::usd::read(path, {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return read->scene;
}

/** An editor's scene that a file's was imported into. **/
boost::shared_ptr<scene::Scene> imported(const interchange::Scene& file, double metres = 1.0) {
    const auto held = boost::make_shared<scene::Scene>();
    v3d::editor::command::Import import(held, scene::exchange::importScene(file, { .rate = RATE, .metres = metres }), "file");
    import.redo();
    return held;
}

/** Whether a node of a scene has a channel, and so moves. **/
bool keyed(const interchange::Scene& file, const std::string& name) {
    return std::ranges::contains(file.channels, nodeCalled(file, name), &interchange::Channel::node);
}

bool skinned(const interchange::Scene& file) {
    return file.nodes[nodeCalled(file, "Body")].skin.has_value();
}

BOOST_AUTO_TEST_SUITE(export_skin_test)

/**
 * A skin alone is written as one, on the mesh as it was modelled, and nothing is baked or noted. It
 * names the joints' nodes, which have their keys. Two items that show one geometry with the same
 * binds share the mesh and the skin. Each file, in the scene's unit, comes back into the editor as
 * it was on every frame.
 **/
BOOST_AUTO_TEST_CASE(a_skin_is_written_as_one) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        bench.held->length(scene::Length::Centimetre);
        bench.skin(3, "Skin", bench.binding());
        bench.play();
        const auto twin = boost::make_shared<scene::item::Mesh>(bench.body->geometry());
        twin->name("Twin");
        bench.held->add(twin);
        BOOST_REQUIRE(bench.held->deformers(twin->id(), bench.body->deformers()));
        const scene::Scene::Revision before = bench.held->revision();

        const Export exported = exportScene(*bench.held, each);

        BOOST_CHECK(bench.held->revision() == before);
        BOOST_CHECK(exported.baked.empty());
        BOOST_CHECK(exported.notes.empty());
        const interchange::Scene& file = exported.scene;
        BOOST_REQUIRE_EQUAL(file.meshes.size(), 1U);
        BOOST_REQUIRE_EQUAL(file.skins.size(), 1U);
        BOOST_CHECK(file.nodes[nodeCalled(file, "Twin")].skin == file.nodes[nodeCalled(file, "Body")].skin);
        BOOST_CHECK_EQUAL(file.skins[0].name, "Lower");
        BOOST_REQUIRE_EQUAL(file.skins[0].joints.size(), 2U);
        BOOST_CHECK_EQUAL(file.skins[0].joints[0].node, nodeCalled(file, "Lower"));
        BOOST_CHECK_EQUAL(file.skins[0].joints[1].node, nodeCalled(file, "Upper"));
        BOOST_CHECK(file.meshes[0].targets.empty() && file.meshes[0].pointKeys.empty());
        BOOST_CHECK(keyed(file, "Upper"));
        interchange::Scene centimetres = file;
        interchange::rescale(&centimetres, 100.0F);
        checkPlayed(bench, centimetres, ROUNDING);

        const boost::shared_ptr<scene::Scene> back = imported(throughFile(file, each, "skin", 0.01), 0.01);
        BOOST_CHECK(back->named("Upper")->kind() == scene::item::Item::Kind::Joint);
        for (int frame = 0; frame <= 14; frame++) {
            BOOST_CHECK_LE(apart(shown(*back, "Body", static_cast<float>(frame)), shown(*bench.held, "Body", static_cast<float>(frame))), 0.001F);
        }
    }
}

/**
 * What does not move beneath a skin is baked into the mesh the skin bends, and a blend shape there
 * is a target. The skin is kept in both formats, and what is read back is as the editor shows it.
 **/
BOOST_AUTO_TEST_CASE(what_is_still_beneath_a_skin_is_baked_into_its_mesh) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        const Skinning binding = bench.binding();
        bench.bend<Bow>(3, "Bow", "amount", 0.4F);
        bench.bend<Blend>(4, "Smile", "weight", 0.0F);
        bench.skin(5, "Skin", binding);
        bench.play();
        bench.drive(bench.body, Stack::path(4, "weight"), { { 1.0F, 0.0F }, { 11.0F, 1.0F } });

        const Export exported = exportScene(*bench.held, each);

        BOOST_CHECK((exported.baked == std::vector<std::string>{ "deformer Bow of mesh Body is baked into its points" }));
        BOOST_CHECK(exported.notes.empty());
        BOOST_CHECK(skinned(exported.scene));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes[0].targets.size(), 1U);
        BOOST_CHECK_EQUAL(exported.scene.meshes[0].targets[0].name, "Smile");
        checkPlayed(bench, exported.scene, ROUNDING);
        checkPlayed(bench, throughFile(exported.scene, each, "skin_beneath"), 0.001F);
    }
}

/**
 * What moves beneath a skin is fitted targets in glTF, which the skin then bends. A joint that
 * makes the mesh larger makes the fit's error larger too, so the targets are fitted closer. USD has
 * no place for a skin beside points at each frame, so there the skin is baked with the rest, and
 * its joints are written and still move.
 **/
BOOST_AUTO_TEST_CASE(what_moves_beneath_a_skin_leaves_it_in_gltf_alone) {
    Bench bench;
    const Skinning binding = bench.binding();
    bench.bend<Turn>(3, "Turn", "angle", 0.0F);
    bench.skin(4, "Skin", binding);
    bench.play();
    bench.drive(bench.body, Stack::path(3, "angle"), { { 1.0F, 0.0F }, { 6.0F, 47.0F }, { 11.0F, 90.0F } });
    bench.lower->scale(glm::vec3(8.0F));

    const Export gltf = exportScene(*bench.held, asTargets());
    BOOST_REQUIRE_EQUAL(gltf.baked.size(), 1U);
    BOOST_CHECK(gltf.baked[0].starts_with("deformer Turn of mesh Body is baked into "));
    BOOST_CHECK(skinned(gltf.scene));
    BOOST_CHECK(!gltf.scene.meshes[0].targets.empty());
    // the rig is at half size, and a point is within reach in the mesh's own space
    checkPlayed(bench, gltf.scene, (REACH * 0.5F) + ROUNDING);
    checkPlayed(bench, throughFile(gltf.scene, asTargets(), "skin_moving"), (REACH * 0.5F) + 0.001F);

    const Export usd = exportScene(*bench.held, asPoints());
    BOOST_CHECK((usd.baked == std::vector<std::string>{ "deformer Turn of mesh Body is baked into its points at each frame",
        "skin Skin of mesh Body is baked into its points at each frame, so the file's joints do not move it" }));
    BOOST_CHECK(!skinned(usd.scene));
    BOOST_CHECK(usd.scene.skins.empty() && usd.scene.meshes[0].influences.empty());
    BOOST_CHECK(keyed(usd.scene, "Upper"));
    checkPlayed(bench, usd.scene, ROUNDING);
    checkPlayed(bench, throughFile(usd.scene, asPoints(), "skin_moving"), 0.001F);
}

/**
 * A skin with a bend after it is baked with the bend, from the frames its joints move on, and the
 * joints are written. The rig, which moves the mesh and the joints together, adds no frame.
 **/
BOOST_AUTO_TEST_CASE(a_skin_beneath_a_bend_is_baked_with_it) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        bench.skin(3, "Skin", bench.binding());
        bench.bend<Bow>(4, "Bow", "amount", 0.2F);
        bench.play();

        const Export exported = exportScene(*bench.held, each);

        BOOST_REQUIRE_EQUAL(exported.baked.size(), 2U);
        BOOST_CHECK(exported.baked[0].starts_with("skin Skin of mesh Body is baked into ") && exported.baked[0].ends_with(", so the file's joints do not move it"));
        BOOST_CHECK(!skinned(exported.scene));
        BOOST_CHECK(keyed(exported.scene, "Upper"));
        const interchange::Mesh& mesh = exported.scene.meshes[0];
        BOOST_CHECK_EQUAL(mesh.pointKeys.size(), each.motion == Baking::Motion::Points ? 11U : 0U);
        checkPlayed(bench, exported.scene, REACH);
        checkPlayed(bench, throughFile(exported.scene, each, "skin_bent"), REACH);
    }

    // with the rig alone moving, the points stay where they are in the mesh
    Bench still;
    still.skin(3, "Skin", still.binding());
    still.bend<Bow>(4, "Bow", "amount", 0.2F);
    still.drive(still.rig, "translation.x", { { 0.0F, 3.0F }, { 14.0F, 5.0F } });
    const Export exported = exportScene(*still.held, asPoints());
    BOOST_CHECK(exported.scene.meshes[0].pointKeys.empty());
    checkPlayed(still, exported.scene, ROUNDING);
}

/**
 * Of two skins the last is the one a format can hold. The first is baked beneath it in glTF, and
 * both are in USD.
 **/
BOOST_AUTO_TEST_CASE(the_last_of_two_skins_is_kept) {
    Bench bench;
    const Skinning binding = bench.binding();
    bench.skin(3, "First", binding);
    bench.skin(4, "Last", binding);
    bench.play();

    const Export gltf = exportScene(*bench.held, asTargets());
    BOOST_REQUIRE_EQUAL(gltf.baked.size(), 1U);
    BOOST_CHECK(gltf.baked[0].starts_with("skin First of mesh Body is baked into "));
    BOOST_CHECK(skinned(gltf.scene));
    checkPlayed(bench, gltf.scene, REACH);

    const Export usd = exportScene(*bench.held, asPoints());
    BOOST_CHECK_EQUAL(usd.baked.size(), 2U);
    BOOST_CHECK(!skinned(usd.scene));
    checkPlayed(bench, usd.scene, ROUNDING);
}

/**
 * A dual quaternion skin is named as one for USD. For glTF it is a linear one, and the note gives
 * the furthest a point then is from its place, over the frames.
 **/
BOOST_AUTO_TEST_CASE(a_dual_quaternion_skin_is_linear_in_gltf) {
    using Method = interchange::skin::Skin::Method;
    Bench bench;
    bench.skin(3, "Skin", bench.binding(Skinning::Method::DualQuaternion));
    bench.play();

    const Export usd = exportScene(*bench.held, asPoints());
    BOOST_CHECK(usd.notes.empty() && usd.baked.empty());
    BOOST_CHECK(usd.scene.skins.at(0).method == Method::DualQuaternion);
    const boost::shared_ptr<scene::Scene> back = imported(throughFile(usd.scene, asPoints(), "skin_dual"));
    BOOST_CHECK(scene::item::as<scene::item::Mesh>(back->named("Body"))->deformers().deformers().at(0).skinning.method == Skinning::Method::DualQuaternion);

    const Export gltf = exportScene(*bench.held, asTargets());
    BOOST_CHECK(gltf.baked.empty());
    BOOST_CHECK(gltf.scene.skins.at(0).method == Method::Linear);
    float most = 0.0F;
    for (int frame = 1; frame <= 11; frame++) {
        const auto at = static_cast<float>(frame);
        const Points wanted = shown(*bench.held, "Body", at);
        const Points found = played(gltf.scene, "Body", at);
        for (std::size_t point = 0; point < wanted.size(); point++) {
            most = std::max(most, glm::distance(found[point], wanted[point]));
        }
        BOOST_CHECK_LE(apart(shown(*back, "Body", at), wanted), 0.001F);
    }
    BOOST_CHECK_GT(most, 0.01F);
    BOOST_CHECK((gltf.notes == std::vector<std::string>{ "skin Skin of mesh Body blends its joints by dual quaternions, which the format does not, so it is written "
        "as a linear skin. A point is at most " + std::format("{:.3g}", most) + " m from where the editor shows it" }));

    // USD splits a scaled joint about another origin
    bench.upper->scale(glm::vec3(1.0F, 2.0F, 1.0F));
    const Export scaled = exportScene(*bench.held, asPoints());
    BOOST_REQUIRE_EQUAL(scaled.notes.size(), 1U);
    BOOST_CHECK(scaled.notes[0].contains("a joint is scaled from where it was bound"));
}

/**
 * A skin names a node once. Two groups that follow a joint at one bind are one joint of it, and two
 * bound at different poses have a node each, the second where the first is.
 **/
BOOST_AUTO_TEST_CASE(a_joint_bound_at_two_poses_has_two_nodes) {
    Bench bench;
    Skinning binding = bench.binding();
    binding.binds[1].joint = bench.lower->documentId();
    Skinning alike = binding;
    alike.binds[1].matrix = alike.binds[0].matrix;
    bench.skin(3, "Skin", binding);
    bench.drive(bench.lower, "rotation.z", { { 1.0F, 0.0F }, { 11.0F, 50.0F } });

    const interchange::Scene two = exportScene(*bench.held, asTargets()).scene;
    BOOST_REQUIRE_EQUAL(two.skins.at(0).joints.size(), 2U);
    const interchange::Node& again = two.nodes[two.skins[0].joints[1].node];
    BOOST_CHECK(again.parent == nodeCalled(two, "Lower"));
    checkPlayed(bench, two, ROUNDING);
    checkPlayed(bench, throughFile(two, asPoints(), "skin_twice"), 0.001F);

    Stack stack = bench.body->deformers();
    BOOST_REQUIRE(stack.follow(3, alike));
    BOOST_REQUIRE(bench.held->deformers(bench.body->id(), stack));
    const interchange::Scene one = exportScene(*bench.held, asTargets()).scene;
    BOOST_CHECK_EQUAL(one.skins.at(0).joints.size(), 1U);
    BOOST_CHECK_EQUAL(one.nodes.size(), 4U);
    checkPlayed(bench, one, ROUNDING);
}

/**
 * A skin that is off, that follows no joint, or whose joints the scene does not have moves nothing,
 * so it is neither written nor noted. A joint there is not leaves its share to the others.
 **/
BOOST_AUTO_TEST_CASE(a_skin_that_moves_nothing_is_not_written) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        bench.skin(3, "Loose", {});
        Skinning gone = bench.binding();
        gone.binds[0].joint = 9000;
        gone.binds[1].joint = 9001;
        bench.skin(4, "Gone", gone);
        bench.skin(5, "Off", bench.binding());
        Stack stack = bench.body->deformers();
        BOOST_REQUIRE(stack.enable(5, false));
        BOOST_REQUIRE(bench.held->deformers(bench.body->id(), stack));
        bench.play();
        const Export none = exportScene(*bench.held, each);
        BOOST_CHECK(none.baked.empty() && none.notes.empty() && none.scene.skins.empty());
        checkPlayed(bench, none.scene, ROUNDING);

        gone.binds[1] = bench.binding().binds[1];
        bench.skin(6, "Half", gone);
        const Export half = exportScene(*bench.held, each);
        BOOST_REQUIRE_EQUAL(half.scene.skins.size(), 1U);
        BOOST_CHECK_EQUAL(half.scene.skins[0].joints.size(), 1U);
        checkPlayed(bench, half.scene, ROUNDING);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
