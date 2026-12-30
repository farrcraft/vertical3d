/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/Loaders.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Recorded.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/metrics.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace interchange = v3d::interchange;
using scene::deform::Skinning;
using scene::item::Joint;
using v3d::interchange::test::checkNear;
using v3d::interchange::test::following;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::placesAt;
using Kind = scene::item::Item::Kind;
using Names = std::vector<std::string>;

constexpr float RATE = 24.0F;

/**
 * A file's scene put into the editor's, as an import does it.
 **/
struct Bench {
    explicit Bench(const interchange::Scene& file, double metres = 1.0) :
        made(scene::exchange::importScene(file, { .rate = RATE, .metres = metres })), import(held, made, "file") {
        import.redo();
    }

    boost::shared_ptr<scene::item::Item> item(const std::string& name) const {
        const auto found = std::ranges::find_if(held->items(), [&name](const auto& each) { return each->name() == name; });
        BOOST_REQUIRE_MESSAGE(found != held->items().end(), "no item is called " << name);
        return *found;
    }

    boost::shared_ptr<scene::item::Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<scene::item::Mesh> found = scene::item::as<scene::item::Mesh>(item(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no mesh");
        return found;
    }

    boost::shared_ptr<Joint> joint(const std::string& name) const {
        const boost::shared_ptr<Joint> found = scene::item::as<Joint>(item(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no joint");
        return found;
    }

    /** What the one skin of a mesh item follows. **/
    Skinning skinning(const std::string& name) const {
        BOOST_REQUIRE_EQUAL(mesh(name)->deformers().deformers().size(), 1U);
        return mesh(name)->deformers().deformers()[0].skinning;
    }

    /** Each bind of the skin of a mesh item, as its group and the name of its joint. **/
    Names follows(const std::string& name) const {
        Names said;
        for (const Skinning::Bind& bind : skinning(name).binds) {
            for (const boost::shared_ptr<scene::item::Item>& each : held->items()) {
                if (each->documentId() == bind.joint) {
                    said.push_back(bind.group + " " + each->name());
                }
            }
        }
        return said;
    }

    /** Where each point of a mesh item is in the scene at a frame. **/
    std::vector<glm::vec3> shown(const std::string& name, float frame) const {
        const scene::evaluation::Evaluation evaluation = held->evaluate(frame);
        const boost::shared_ptr<const v3d::brep::BRep> geometry = evaluation.shape(*mesh(name)).geometry;
        const glm::mat4 world = evaluation.placed(mesh(name)->id()).world;
        std::vector<glm::vec3> points;
        points.reserve(geometry->vertexCount());
        for (v3d::brep::Index point = 0; point < geometry->vertexCount(); point++) {
            points.emplace_back(world * glm::vec4(geometry->vertex(point)->point(), 1.0F));
        }
        return points;
    }

    /** The point of a mesh item's geometry at each point of a file's mesh, no two in one place. **/
    std::vector<std::size_t> pointsOf(const std::string& name, const interchange::Mesh& source, float scale = 1.0F) const {
        const v3d::brep::BRep& geometry = *mesh(name)->geometry();
        std::vector<std::size_t> found;
        found.reserve(source.points.size());
        for (const glm::vec3& place : source.points) {
            v3d::brep::Index at = 0;
            while (at < geometry.vertexCount() && glm::distance(geometry.vertex(at)->point(), place * scale) > 1e-4F * scale) {
                at++;
            }
            BOOST_REQUIRE_LT(at, geometry.vertexCount());
            found.push_back(at);
        }
        return found;
    }

    boost::shared_ptr<scene::Scene> held = boost::make_shared<scene::Scene>();
    scene::exchange::Import made;
    v3d::editor::command::Import import;
};

/** A mesh of a USD fixture: the file, the mesh's node in the scene that was read, and its prim. **/
struct Staged {
    std::string file;
    std::string node;
    std::string prim;
};

/** The scene two joints bend a mesh in, with no targets, so that the skin is its one deformer. **/
interchange::Scene bent() {
    interchange::Scene file = following();
    file.meshes[0].targets.clear();
    file.nodes[3].weights.clear();
    file.weightKeys.clear();
    return file;
}

std::string pathOf(const std::string& name) {
    return (boost::filesystem::path(V3D_INTERCHANGE_DATA) / name).string();
}

interchange::Scene readFile(const std::string& name) {
    const interchange::Read read = name.ends_with(".usda") ? interchange::usd::read(pathOf(name), {}) : interchange::gltf::read(pathOf(name), {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return read->scene;
}

/** Check that a mesh is, on each frame, where a file's scene has it. **/
void checkShown(const Bench& bench, const interchange::Scene& file, const std::string& name, const std::vector<float>& frames, float scale = 1.0F) {
    const std::vector<std::size_t> points = bench.pointsOf(name, file.meshes[*file.nodes[nodeCalled(file, name)].mesh], scale);
    for (const float frame : frames) {
        BOOST_TEST_CONTEXT(name << " on frame " << frame) {
            const std::vector<glm::vec3> shown = bench.shown(name, frame);
            const std::vector<glm::vec3> expected = placesAt(file, name, frame / RATE);
            for (std::size_t point = 0; point < expected.size(); point++) {
                checkNear(shown[points[point]] / scale, expected[point]);
            }
        }
    }
}

/**
 * Check that a mesh of a stage is where OpenUSD's own BakeSkinning puts it on each frame. OpenUSD
 * puts a point with no weight at the skeleton's origin, so such a point is not checked.
 **/
void checkBaked(const Bench& bench, const interchange::Scene& file, const Staged& staged, const std::vector<float>& frames) {
    const std::string& name = staged.node;
    const interchange::Mesh& source = file.meshes[*file.nodes[nodeCalled(file, name)].mesh];
    const std::vector<std::size_t> points = bench.pointsOf(name, source);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(pathOf(staged.file));
    BOOST_REQUIRE(stage);
    BOOST_REQUIRE(pxr::UsdSkelBakeSkinning(stage->Traverse()));
    const pxr::UsdGeomMesh mesh(stage->GetPrimAtPath(pxr::SdfPath(staged.prim)));
    BOOST_REQUIRE_MESSAGE(mesh, "no mesh is at " << staged.prim);
    // the reader turns a stage that is z up
    const bool turned = pxr::UsdGeomGetStageUpAxis(stage) == pxr::UsdGeomTokens->z;
    for (const float frame : frames) {
        BOOST_TEST_CONTEXT(name << " on frame " << frame) {
            pxr::VtArray<pxr::GfVec3f> baked;
            BOOST_REQUIRE(mesh.GetPointsAttr().Get(&baked, pxr::UsdTimeCode(frame)));
            BOOST_REQUIRE_EQUAL(baked.size(), points.size());
            const pxr::GfMatrix4d place = mesh.ComputeLocalToWorldTransform(pxr::UsdTimeCode(frame));
            const std::vector<glm::vec3> shown = bench.shown(name, frame);
            for (std::size_t point = 0; point < points.size(); point++) {
                if (!source.influences[point].empty()) {
                    const pxr::GfVec3f wanted(place.Transform(baked[point]));
                    checkNear(shown[points[point]], turned ? glm::vec3(wanted[0], wanted[2], -wanted[1]) : glm::vec3(wanted[0], wanted[1], wanted[2]));
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE(import_skin_test)

/**
 * A node a skin names is a joint that rests where the file has it, with its keys measured from
 * there, and any other stays the kind it was. The mesh's points are where the file has them on
 * every frame, one with a weight above one and one that follows no joint among them, in either
 * unit.
 **/
BOOST_AUTO_TEST_CASE(a_skinned_mesh_moves_as_its_file_does) {
    const interchange::Scene file = bent();
    const Bench bench(file);

    BOOST_CHECK(bench.made.notes.empty());
    BOOST_CHECK(bench.item("Rig")->kind() == Kind::Group);
    BOOST_CHECK(bench.item("Body")->kind() == Kind::Mesh);
    const boost::shared_ptr<Joint> upper = bench.joint("Upper");
    BOOST_CHECK(bench.held->parent(upper->id()) == bench.joint("Lower"));
    BOOST_CHECK(upper->rest().matrix() == file.nodes[2].placement.matrix());
    BOOST_CHECK(upper->placement().matrix() == glm::mat4(1.0F));
    BOOST_CHECK_EQUAL(bench.skinning("Body").binds.size(), 2U);
    BOOST_CHECK(bench.skinning("Body").method == Skinning::Method::Linear);
    BOOST_CHECK_EQUAL(bench.mesh("Body")->deformers().deformers()[0].name, "Skin");
    BOOST_CHECK(scene::deform::fits(bench.skinning("Body"), *bench.mesh("Body")->geometry()).has_value());
    BOOST_CHECK(bench.mesh("Body")->geometry()->validate().has_value());

    const std::vector<float> frames{ 0.0F, 6.0F, 18.0F, 21.0F, 24.0F };
    checkShown(bench, file, "Body", frames);
    checkShown(Bench(file, 0.01), file, "Body", frames, 100.0F);
}

/**
 * A joint is measured from its rest in every part a file keys, with the tangents of a cubic
 * spline, and stands where the file's node does.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_keyed_from_its_rest) {
    interchange::Scene file = bent();
    file.nodes[2].placement.rotation = scene::fromEuler(glm::vec3(20.0F, 0.0F, 0.0F), scene::item::Item::Order::XYZ);
    file.nodes[2].placement.scale = glm::vec3(2.0F, 4.0F, 1.0F);
    interchange::Channel moved;
    moved.node = 2;
    moved.path = interchange::Channel::Path::Translation;
    moved.interpolation = interchange::Channel::Interpolation::CubicSpline;
    moved.times = { 0.0F, 1.0F };
    moved.values = { glm::vec4(0.0F, 1.0F, 0.0F, 0.0F), glm::vec4(2.0F, 1.0F, 0.0F, 0.0F) };
    moved.inTangents = { glm::vec4(0.0F), glm::vec4(3.0F, 0.0F, 0.0F, 0.0F) };
    moved.outTangents = { glm::vec4(1.0F, 0.0F, 0.0F, 0.0F), glm::vec4(0.0F) };
    interchange::Channel grown = moved;
    grown.path = interchange::Channel::Path::Scale;
    grown.values = { glm::vec4(2.0F, 4.0F, 1.0F, 0.0F), glm::vec4(4.0F, 2.0F, 1.0F, 0.0F) };
    file.channels.push_back(moved);
    file.channels.push_back(grown);
    const Bench bench(file);

    const scene::Curves curves = bench.held->curves(bench.joint("Upper")->id());
    BOOST_CHECK_SMALL(curves.at("translation.y").keys()[0].value, 1e-5F);
    BOOST_CHECK_CLOSE(curves.at("rotation.x").keys()[0].value, -20.0F, 0.01F);
    BOOST_CHECK_CLOSE(curves.at("scale.x").keys()[1].value, 2.0F, 0.01F);
    BOOST_CHECK_CLOSE(curves.at("scale.y").keys()[1].value, 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(curves.at("scale.x").keys()[0].out, 0.5F / RATE, 0.01F);
    checkShown(bench, file, "Body", { 0.0F, 9.0F, 18.0F, 24.0F });
}

/**
 * A bone runs to the joint beneath it, along the axis nearest to it. A joint with none beneath it
 * takes the length and the axis of the one above, and one alone has a new joint's.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_as_long_as_its_bone) {
    interchange::Scene file = bent();
    file.nodes[2].placement.position = glm::vec3(0.5F, -3.0F, 0.0F);
    const Bench bench(file);
    for (const std::string name : { "Lower", "Upper" }) {
        BOOST_CHECK_CLOSE(bench.joint(name)->length(), glm::length(glm::vec3(0.5F, -3.0F, 0.0F)), 0.001F);
        BOOST_CHECK(bench.joint(name)->axis() == Joint::Axis::MinusY);
    }

    file.nodes[2].parent = 0;
    const Bench apart(file);
    BOOST_CHECK_EQUAL(apart.joint("Upper")->length(), Joint().length());
    BOOST_CHECK(apart.joint("Upper")->axis() == Joint::Axis::X);
}

/**
 * What a joint's node holds is beneath the joint. A joint scaled to nothing on an axis, which is no
 * rest, stands where the file has it all the same.
 **/
BOOST_AUTO_TEST_CASE(a_joint_holds_what_its_node_does) {
    interchange::Scene file = bent();
    file.lights.emplace_back();
    file.nodes[1].light = 0;
    file.nodes[1].visible = false;
    file.nodes[1].renders = false;
    file.nodes[2].placement.scale = glm::vec3(1.0F, 0.0F, 1.0F);
    const Bench bench(file);

    const boost::shared_ptr<Joint> lower = bench.joint("Lower");
    BOOST_CHECK(!lower->shown().views);
    BOOST_CHECK(bench.item("Lower.001")->kind() == Kind::Light);
    BOOST_CHECK(bench.held->parent(bench.item("Lower.001")->id()) == lower);
    BOOST_CHECK(Joint::valid(bench.joint("Upper")->rest()));
    BOOST_CHECK_EQUAL(bench.joint("Upper")->scale().y, 0.0F);
    checkNear(glm::vec3(bench.held->evaluate(0.0F).placed(bench.joint("Upper")->id()).world[3]),
        glm::vec3(v3d::interchange::test::standing(2, file, 0.0F)[3]));
}

/**
 * A mesh two nodes show with two skins is one geometry, whose groups each item binds to joints of
 * its own. A node that shows it with none has no skin. The second skin has a joint more, whose
 * group follows the others.
 **/
BOOST_AUTO_TEST_CASE(two_skins_share_one_geometry) {
    interchange::Scene file = bent();
    interchange::Node extra;
    extra.name = "Extra";
    extra.placement.position = glm::vec3(3.0F, 0.0F, 0.0F);
    interchange::Node twin;
    twin.name = "Twin";
    twin.mesh = 0;
    twin.skin = 1;
    interchange::Node plain;
    plain.name = "Plain";
    plain.mesh = 0;
    file.nodes.push_back(extra);
    file.nodes.push_back(twin);
    file.nodes.push_back(plain);
    file.skins.push_back({ .name = "TwinSkin", .joints = { { .node = 2 }, { .node = 4 }, { .node = 0 } }, .method = interchange::skin::Skin::Method::DualQuaternion });
    const Bench bench(file);

    BOOST_CHECK(bench.mesh("Body")->geometry() == bench.mesh("Twin")->geometry());
    BOOST_CHECK(bench.mesh("Body")->geometry()->groups() == Names({ "Lower", "Upper", "Rig" }));
    BOOST_CHECK(bench.follows("Body") == Names({ "Lower Lower", "Upper Upper" }));
    BOOST_CHECK(bench.follows("Twin") == Names({ "Lower Upper", "Upper Extra", "Rig Rig" }));
    BOOST_CHECK(bench.skinning("Body").method == Skinning::Method::Linear);
    BOOST_CHECK(bench.skinning("Twin").method == Skinning::Method::DualQuaternion);
    BOOST_CHECK(bench.mesh("Plain")->deformers().empty());
    checkShown(bench, file, "Body", { 0.0F, 12.0F, 24.0F });
    checkShown(bench, file, "Plain", { 12.0F });
}

/**
 * Joints of one name give two groups, the second numbered as an item is, and one with no name a
 * group called as its item is.
 **/
BOOST_AUTO_TEST_CASE(groups_are_named_apart) {
    interchange::Scene file = bent();
    file.nodes[1].name = "Bone";
    file.nodes[2].name = "Bone";
    interchange::Node blank;
    blank.parent = 2;
    file.nodes.push_back(blank);
    file.skins[0].joints.push_back({ .node = 4 });
    const Bench bench(file);
    BOOST_CHECK(bench.mesh("Body")->geometry()->groups() == Names({ "Bone", "Bone.001", "Joint" }));
    BOOST_CHECK(bench.follows("Body") == Names({ "Bone Bone", "Bone.001 Bone.001", "Joint Joint" }));
}

/**
 * Two points in one place are one where the same joints move them, and stay apart where joints part
 * them, as the lips of a closed mouth do.
 **/
BOOST_AUTO_TEST_CASE(joints_can_part_points_in_one_place) {
    interchange::Scene file = bent();
    interchange::Mesh& mesh = file.meshes[0];
    mesh = interchange::Mesh();
    mesh.name = "Lips";
    // two squares that meet along x = 1, where the second has points of its own
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 2.0F, 0.0F, 0.0F },
        { 2.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F } };
    mesh.counts = { 4, 4 };
    mesh.indices = { 0, 1, 2, 3, 4, 5, 6, 7 };
    mesh.influences.assign(8, { { .joint = 0, .weight = 1.0F } });
    mesh.influences[7] = { { .joint = 1, .weight = 1.0F } };
    mesh.creases = { { .from = 6, .to = 7, .sharpness = 2.0F } };
    const Bench bench(file);

    BOOST_CHECK(bench.made.notes.empty());
    const v3d::brep::BRep& geometry = *bench.mesh("Body")->geometry();
    BOOST_CHECK(geometry.validate().has_value());
    BOOST_REQUIRE_EQUAL(geometry.vertexCount(), 7U);
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(weights);
    std::vector<v3d::brep::Index> groups;
    for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
        BOOST_REQUIRE_EQUAL((*weights)[point].size(), 1U);
        if (geometry.vertex(point)->point() == glm::vec3(1.0F, 1.0F, 0.0F)) {
            groups.push_back((*weights)[point][0].group);
        }
    }
    std::ranges::sort(groups);
    BOOST_CHECK(groups == std::vector<v3d::brep::Index>({ 0U, 1U }));
    const auto* const creases = geometry.attributes().values<float>(v3d::brep::Attributes::EDGE_CREASE);
    BOOST_REQUIRE(creases);
    BOOST_CHECK_EQUAL(std::ranges::count(*creases, 2.0F), 1);
}

/**
 * A skin that does not fit its mesh is left out, and so is a joint whose matrix is not finite. Each
 * has a note. An attribute of the file with the name of a mesh's weights is left out as well, since
 * the weights would have no place.
 **/
BOOST_AUTO_TEST_CASE(what_no_skin_can_hold_is_noted) {
    interchange::Scene file = bent();
    file.skins[0].joints[1].inverseBind[3].x = std::numeric_limits<float>::infinity();
    file.meshes[0].others.emplace_back(interchange::mesh::Attribute<float>{ .name = "weights", .domain = interchange::mesh::Domain::Point,
        .values = std::vector<float>(file.meshes[0].points.size(), 0.5F) });
    const Bench bench(file);
    BOOST_CHECK(bench.follows("Body") == Names({ "Lower Lower" }));
    BOOST_REQUIRE_EQUAL(bench.made.notes.size(), 2U);
    BOOST_CHECK(bench.made.notes[0].contains("attribute weights of mesh BodyMesh"));
    BOOST_CHECK(bench.made.notes[1].contains("joint Upper of skin BodySkin has a matrix that is not finite"));
    BOOST_CHECK(bench.mesh("Body")->geometry()->validate().has_value());

    file.meshes[0].influences.pop_back();
    const Bench unfit(file);
    BOOST_CHECK(unfit.mesh("Body")->deformers().empty());
    BOOST_CHECK(unfit.mesh("Body")->geometry()->groups().empty());
    BOOST_CHECK(unfit.item("Lower")->kind() == Kind::Joint);
    BOOST_CHECK_EQUAL(std::ranges::count_if(unfit.made.notes, [](const std::string& note) { return note.contains("node Body wears a skin that does not fit"); }), 1);
}

/**
 * An import with a skin is one change. Undone, it leaves nothing, and done again it binds the same
 * joints.
 **/
BOOST_AUTO_TEST_CASE(an_import_with_a_skin_is_one_change) {
    const interchange::Scene file = bent();
    Bench bench(file);
    const Skinning before = bench.skinning("Body");
    bench.import.undo();
    BOOST_CHECK(bench.held->items().empty());
    bench.import.redo();
    BOOST_CHECK(bench.skinning("Body") == before);
    BOOST_CHECK(bench.follows("Body") == Names({ "Lower Lower", "Upper Upper" }));
    checkShown(bench, file, "Body", { 0.0F, 24.0F });

    // a second import follows joints of its own
    v3d::editor::command::Import again(bench.held, scene::exchange::importScene(file, { .rate = RATE }), "file");
    again.redo();
    BOOST_CHECK(bench.follows("Body.001") == Names({ "Lower Lower.001", "Upper Upper.001" }));
}

/**
 * A skin Blender exported, in either format, puts each point where Blender does as its bones turn.
 **/
BOOST_AUTO_TEST_CASE(blenders_skin_is_shown_as_blender_shows_it) {
    std::ifstream stream(pathOf("skins.json"));
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    const boost::json::object recorded = boost::json::parse(text).as_object();
    for (const std::string name : { "skins.glb", "skins.usda" }) {
        const interchange::Scene file = readFile(name);
        const Bench bench(file);
        BOOST_CHECK(bench.made.notes.empty());
        BOOST_CHECK(bench.item("Rig")->kind() == Kind::Group);
        // the glTF exporter's times begin at frame 1 as well
        for (const auto& [key, frame] : { std::pair("1", 1.0F), std::pair("3", 3.0F), std::pair("5", 5.0F) }) {
            BOOST_TEST_CONTEXT(name << " on frame " << key) {
                v3d::interchange::test::checkRecorded(recorded.at(key).as_array(), bench.shown("Arm", frame));
            }
        }
    }
}

/**
 * The points of a glTF skin are those the engine's palette gives for the file's own skeleton and
 * clip.
 **/
BOOST_AUTO_TEST_CASE(a_gltf_skin_matches_the_engines_palette) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(V3D_INTERCHANGE_DATA, logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Model> loaded = manager.load<v3d::asset::media::kind::Model>("skins.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    const v3d::animation::Skeleton& skeleton = loaded->model()->skeleton();
    BOOST_REQUIRE_EQUAL(loaded->model()->clips().size(), 1U);
    std::map<std::string, std::size_t> jointNamed;
    for (std::size_t joint = 0; joint < skeleton.joints.size(); joint++) {
        jointNamed[skeleton.joints[joint].name] = joint;
    }

    const interchange::Scene file = readFile("skins.glb");
    const Bench bench(file);
    const interchange::Mesh& mesh = file.meshes[*file.nodes[nodeCalled(file, "Arm")].mesh];
    const std::vector<std::size_t> points = bench.pointsOf("Arm", mesh);
    for (const float frame : { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F }) {
        v3d::animation::Pose pose = v3d::animation::rest(skeleton);
        v3d::animation::sample(loaded->model()->clips()[0], frame / RATE, &pose);
        std::vector<glm::mat4> palette;
        v3d::animation::palette(skeleton, pose, &palette);
        const std::vector<glm::vec3> shown = bench.shown("Arm", frame);
        BOOST_TEST_CONTEXT("frame " << frame) {
            for (std::size_t point = 0; point < points.size(); point++) {
                glm::vec4 place(0.0F);
                for (const interchange::mesh::Influence& influence : mesh.influences[point]) {
                    const std::string& name = file.nodes[file.skins[0].joints[influence.joint].node].name;
                    place += influence.weight * (palette[jointNamed.at(name)] * glm::vec4(mesh.points[point], 1.0F));
                }
                checkNear(shown[points[point]], glm::vec3(place) / place.w);
            }
        }
    }
}

/**
 * The points of a USD skin are those OpenUSD's BakeSkinning gives, for one that is linear and for
 * one that blends dual quaternions.
 **/
BOOST_AUTO_TEST_CASE(a_usd_skin_matches_bake_skinning) {
    const interchange::Scene arm = readFile("skins.usda");
    checkBaked(Bench(arm), arm, { "skins.usda", "Arm", "/root/Rig/Arm/ArmMesh" }, { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F });

    const interchange::Scene forms = readFile("skeleton_forms.usda");
    const Bench bench(forms);
    BOOST_CHECK(bench.skinning("Plank").method == Skinning::Method::Linear);
    BOOST_CHECK(bench.skinning("Curl").method == Skinning::Method::DualQuaternion);
    const std::vector<float> frames{ 0.0F, 5.0F, 12.0F, 20.0F, 24.0F };
    checkBaked(bench, forms, { "skeleton_forms.usda", "Plank", "/Rig/Plank" }, frames);
    checkBaked(bench, forms, { "skeleton_forms.usda", "Curl", "/Rig/Curl" }, frames);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
