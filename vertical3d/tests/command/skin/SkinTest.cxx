/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
namespace weight = v3d::editor::command::weight;
using v3d::brep::Index;
using v3d::editor::command::skin::Change;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using Names = std::vector<std::string>;
using Points = std::vector<glm::vec3>;

/**
 * A chain of three joints along x, called hip, knee and foot, and a flat mesh of four points called
 * Leg, which stands two above its own origin. It is a sliver round the chain, whose points are so
 * near the bones of hip, knee, foot and hip that each is wholly in the group of that joint.
 **/
struct Bench {
    Bench() {
        const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();
        BOOST_REQUIRE_EQUAL(plane->vertexCount(), held.size());
        for (std::size_t each = 0; each < held.size(); each++) {
            plane->vertex(static_cast<Index>(each))->point(held[each]);
        }
        leg = boost::make_shared<Mesh>(plane);
        leg->name("Leg");
        leg->translation(glm::vec3(0.0F, 2.0F, 0.0F));
        scene->add(leg);
        for (const char* const name : { "hip", "knee", "foot" }) {
            const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
            joint->name(name);
            joint->rest({ .position = glm::vec3(joints.empty() ? 0.0F : 1.0F, 0.0F, 0.0F) });
            scene->add(joint);
            if (!joints.empty()) {
                BOOST_REQUIRE(scene->parent(joint->id(), joints.back()->id()));
            }
            joints.push_back(joint);
        }
    }

    Change::Subject subject() const {
        return { .scene = scene, .mesh = leg };
    }

    /** Do a change that was made, and changes something. **/
    template <typename T>
    static T done(const std::expected<T, v3d::type::Failure>& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(!(*made)->empty(), (*made)->said());
        (*made)->redo();
        return *made;
    }

    static std::string refused(const Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    static const std::vector<deform::Skinning::Bind>& binds(const Mesh& mesh) {
        return mesh.deformers().deformers().back().skinning.binds;
    }

    /** The groups a mesh's last deformer binds, each with the joint it follows. **/
    Names follows(const Mesh& mesh) const {
        Names made;
        for (const deform::Skinning::Bind& bind : binds(mesh)) {
            std::string joint = "nothing";
            for (const auto& each : scene->items()) {
                joint = each->documentId() == bind.joint ? each->name() : joint;
            }
            made.push_back(bind.group + " " + joint);
        }
        return made;
    }

    /** The name of the group each point of a mesh is wholly in, or nothing for one that is not. **/
    static Names wholly(const Mesh& mesh) {
        const v3d::brep::BRep& geometry = *mesh.geometry();
        Names made(geometry.vertexCount());
        for (Index point = 0; point < geometry.vertexCount(); point++) {
            for (Index group = 0; group < geometry.groups().size(); group++) {
                if (v3d::brep::weight::weightOf(geometry, point, group) == 1.0F) {
                    made[point] += geometry.groups()[group];
                }
            }
        }
        return made;
    }

    /** How far each point of a mesh is from where it was modelled. **/
    Points moved(const Mesh& mesh) const {
        const auto shape = scene->evaluate().shape(mesh);
        Points made;
        for (Index point = 0; point < shape.geometry->vertexCount(); point++) {
            made.push_back(shape.geometry->vertex(point)->point() - mesh.geometry()->vertex(point)->point());
        }
        return made;
    }

    /** Whether each point has moved so far. **/
    bool near(const Mesh& mesh, const Points& expected) const {
        const Points found = moved(mesh);
        for (std::size_t each = 0; each < found.size(); each++) {
            if (!(glm::distance(found[each], expected[each]) < 1e-5F)) {
                return false;
            }
        }
        return found.size() == expected.size();
    }

    const Points held{ { 0.2F, -2.002F, 0.0F }, { 1.4F, -2.002F, 0.0F }, { 2.6F, -1.998F, 0.0F }, { 0.8F, -1.998F, 0.0F } };
    const Points still{ glm::vec3(0.0F), glm::vec3(0.0F), glm::vec3(0.0F), glm::vec3(0.0F) };
    const glm::vec3 up{ 0.0F, 3.0F, 0.0F };
    boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    boost::shared_ptr<Mesh> leg;
    std::vector<boost::shared_ptr<Joint>> joints;
};

BOOST_AUTO_TEST_SUITE(skin_command_test)

/**
 * Binding adds a skin and a group for each joint, and weighs each point by the joints near it. The
 * mesh is as it was modelled until a joint moves. Undo takes all of it back.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_bound_to_joints, Bench) {
    const Change::Made made = Change::bind(subject(), joints);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK(leg->deformers().empty());
    BOOST_CHECK(leg->geometry()->groups().empty());
    const boost::shared_ptr<Change> command = done(made);
    BOOST_CHECK_EQUAL(command->said(), "bound Leg to 3 joints, and weighed 4 vertices");
    BOOST_CHECK(leg->geometry()->groups() == (Names{ "hip", "knee", "foot" }));
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "knee knee", "foot foot" }));
    BOOST_CHECK(wholly(*leg) == (Names{ "hip", "knee", "foot", "hip" }));
    BOOST_CHECK(near(*leg, still));
    const std::int64_t id = leg->deformers().named("Skin")->id;
    BOOST_CHECK_EQUAL(scene->nextDocumentId(), id + 1);

    joints[1]->translation(up);
    BOOST_CHECK(near(*leg, { glm::vec3(0.0F), up, up, glm::vec3(0.0F) }));
    command->undo();
    BOOST_CHECK(leg->deformers().empty());
    BOOST_CHECK(leg->geometry()->groups().empty());
    command->redo();
    BOOST_CHECK_EQUAL(leg->deformers().named("Skin")->id, id);
    BOOST_CHECK(near(*leg, { glm::vec3(0.0F), up, up, glm::vec3(0.0F) }));
}

/**
 * A joint's bones run to the joints beneath it, past what stands between them, and not to its own
 * tip. Two joints beneath one give it a bone to each.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_is_measured_from_the_bones_a_view_draws, Bench) {
    const boost::shared_ptr<v3d::editor::scene::item::Group> between = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<Joint> toe = boost::make_shared<Joint>();
    const boost::shared_ptr<Joint> heel = boost::make_shared<Joint>();
    toe->name("toe");
    toe->rest({ .position = glm::vec3(0.0F, 5.0F, 0.0F) });
    heel->rest({ .position = glm::vec3(0.0F, -4.0F, 0.0F) });
    scene->add(between);
    scene->add(toe);
    scene->add(heel);
    BOOST_REQUIRE(scene->parent(between->id(), joints[2]->id()));
    BOOST_REQUIRE(scene->parent(toe->id(), between->id()));
    BOOST_REQUIRE(scene->parent(heel->id(), joints[2]->id()));
    const Points points{ { 0.5F, -2.2F, 0.0F }, { 2.3F, -5.0F, 0.0F }, { 2.3F, 1.0F, 0.0F }, { 2.6F, 3.5F, 0.0F } };
    for (std::size_t each = 0; each < points.size(); each++) {
        leg->geometry()->vertex(static_cast<Index>(each))->point(points[each]);
    }
    leg->geometry()->touch();
    done(Change::bind(subject(), { joints[0], joints[1], joints[2], toe, heel }));
    const v3d::brep::BRep& geometry = *leg->geometry();
    Names most;
    for (Index point = 0; point < geometry.vertexCount(); point++) {
        Index greatest = 0;
        for (Index group = 0; group < geometry.groups().size(); group++) {
            greatest = v3d::brep::weight::weightOf(geometry, point, group) > v3d::brep::weight::weightOf(geometry, point, greatest) ? group : greatest;
        }
        most.push_back(geometry.groups()[greatest]);
    }
    BOOST_CHECK(most == (Names{ "hip", "foot", "foot", "toe" }));
}

/**
 * Bound again, a mesh is as it was modelled in the new pose, and keeps the weights it has. It
 * follows the joints it is given and no other. A bind where it is bound already changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_bound_again_where_it_stands, Bench) {
    done(Change::bind(subject(), joints));
    BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), { 0 }, 0, 0.0F, {}).has_value());
    BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), { 0 }, 2, 1.0F, {}).has_value());
    leg->geometry()->touch();
    const Names weights = wholly(*leg);
    joints[1]->translation(up);
    leg->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    const boost::shared_ptr<Change> again = done(Change::bind(subject(), joints));
    BOOST_CHECK_EQUAL(again->said(), "bound Leg to 3 joints");
    BOOST_CHECK_EQUAL(leg->deformers().deformers().size(), 1U);
    BOOST_CHECK(near(*leg, still));
    BOOST_CHECK(wholly(*leg) == weights);

    const Change::Made same = Change::bind(subject(), joints);
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
    BOOST_CHECK_EQUAL((*same)->said(), "bind skin: Leg is bound to them there already");

    joints[1]->translation(glm::vec3(0.0F));
    leg->translation(glm::vec3(0.0F, 2.0F, 0.0F));
    done(Change::bind(subject(), { joints[2], joints[2] }));
    BOOST_CHECK(follows(*leg) == Names{ "foot foot" });
    // a point that was in the groups of the others follows none of them, so it goes to the foot
    BOOST_CHECK(wholly(*leg) == (Names{ "foot", "kneefoot", "foot", "hipfoot" }));
}

/**
 * An unbound skin moves nothing, and keeps its place, its name and its method. The weights stay for
 * the next bind.
 **/
BOOST_FIXTURE_TEST_CASE(a_skin_is_unbound, Bench) {
    v3d::editor::test::deformable(scene.get());
    done(Change::bind(subject(), joints));
    done(Change::blend(subject(), deform::Skinning::Method::DualQuaternion));
    done(v3d::editor::command::Deform::add(scene, leg, "turn", ""));
    const deform::Stack bound = leg->deformers();
    const Names weights = wholly(*leg);
    const boost::shared_ptr<Change> command = done(Change::unbind(subject()));
    BOOST_CHECK_EQUAL(command->said(), "unbound Skin of Leg");
    BOOST_REQUIRE_EQUAL(leg->deformers().deformers().size(), 2U);
    BOOST_CHECK_EQUAL(leg->deformers().deformers().front().name, "Skin");
    BOOST_CHECK(leg->deformers().deformers().front().skinning == deform::Skinning{ .method = deform::Skinning::Method::DualQuaternion });
    BOOST_CHECK(wholly(*leg) == weights);
    BOOST_CHECK((*Change::unbind(subject()))->empty());

    const boost::shared_ptr<Change> again = done(Change::bind(subject(), joints));
    BOOST_CHECK(leg->deformers() == bound);
    again->undo();
    command->undo();
    BOOST_CHECK(leg->deformers() == bound);
}

/**
 * Binding one of two items that share a geometry leaves the other following its own skeleton.
 **/
BOOST_FIXTURE_TEST_CASE(two_items_of_a_geometry_are_bound_apart, Bench) {
    done(Change::bind(subject(), joints));
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(leg->geometry());
    const boost::shared_ptr<Joint> pole = boost::make_shared<Joint>();
    pole->name("pole");
    other->translation(leg->translation());
    scene->add(other);
    scene->add(pole);
    done(Change::bind({ .scene = scene, .mesh = other }, { pole }));
    pole->translation(up);
    BOOST_CHECK(near(*other, { up, up, up, up }));
    BOOST_CHECK(near(*leg, still));
    joints[1]->translation(up);
    BOOST_CHECK(near(*leg, { glm::vec3(0.0F), up, up, glm::vec3(0.0F) }));
}

/**
 * A group is given another joint, where that stood when the skin was bound to it, or none.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_is_mapped_to_a_joint, Bench) {
    done(Change::bind(subject(), joints));
    joints[0]->translation(up);
    const boost::shared_ptr<Change> mapped = done(Change::map(subject(), "foot", joints[0]));
    BOOST_CHECK_EQUAL(mapped->said(), "the weight group foot of Leg follows hip");
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "knee knee", "foot hip" }));
    BOOST_CHECK(binds(*leg)[2].matrix == binds(*leg)[0].matrix);
    BOOST_CHECK(near(*leg, { up, up, up, up }));

    const boost::shared_ptr<Change> none = done(Change::map(subject(), "knee", nullptr));
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "foot hip" }));
    BOOST_CHECK(near(*leg, { up, glm::vec3(0.0F), up, up }));
    // a joint the skin does not follow is bound as it stands
    const boost::shared_ptr<Change> back = done(Change::map(subject(), "knee", joints[1]));
    BOOST_CHECK(near(*leg, { up, glm::vec3(0.0F), up, up }));
    BOOST_CHECK((*Change::map(subject(), "knee", joints[1]))->empty());
    back->undo();
    none->undo();
    mapped->undo();
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "knee knee", "foot foot" }));

    // a joint with two groups keeps both when the mesh is bound again
    mapped->redo();
    done(Change::bind(subject(), { joints[0], joints[1] }));
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "foot hip", "knee knee" }));
}

/**
 * The skins of every item that shows a geometry follow a group that is renamed, and lose one that
 * is removed. Undo gives both back.
 **/
BOOST_FIXTURE_TEST_CASE(skins_follow_the_names_of_the_groups, Bench) {
    done(Change::bind(subject(), joints));
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(leg->geometry());
    other->name("Other");
    scene->add(other);
    done(Change::bind({ .scene = scene, .mesh = other }, joints));
    const weight::Change::Subject weighed{ .scene = scene, .mesh = other };
    const boost::shared_ptr<weight::Change> renamed = done(weight::renameGroup(weighed, { .group = "knee", .name = "hip" }));
    for (const boost::shared_ptr<Mesh>& each : { leg, other }) {
        BOOST_CHECK(follows(*each) == (Names{ "hip hip", "hip.001 knee", "foot foot" }));
    }
    joints[1]->translation(up);
    BOOST_CHECK(near(*leg, { glm::vec3(0.0F), up, up, glm::vec3(0.0F) }));

    const boost::shared_ptr<weight::Change> removed = done(weight::removeGroup(weighed, "hip.001"));
    for (const boost::shared_ptr<Mesh>& each : { leg, other }) {
        BOOST_CHECK(follows(*each) == (Names{ "hip hip", "foot foot" }));
    }
    removed->undo();
    renamed->undo();
    for (const boost::shared_ptr<Mesh>& each : { leg, other }) {
        BOOST_CHECK(follows(*each) == (Names{ "hip hip", "knee knee", "foot foot" }));
    }
}

/**
 * A joint that is deleted leaves its group with no joint, and the command names the skin. A mesh
 * that is deleted with it keeps what it follows. Undo puts the map back.
 **/
BOOST_FIXTURE_TEST_CASE(a_deleted_joint_leaves_its_group_with_none, Bench) {
    done(Change::bind(subject(), joints));
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(leg->geometry());
    scene->add(other);
    done(Change::bind({ .scene = scene, .mesh = other }, joints));
    joints[2]->translation(up);
    const Points shown = moved(*leg);

    v3d::editor::command::Remove command(scene, { joints[1], other });
    BOOST_CHECK_EQUAL(command.lost(), ". Skins no longer follow a joint that was removed: Skin of Leg");
    BOOST_CHECK_EQUAL(binds(*leg).size(), 3U);
    command.redo();
    BOOST_CHECK(follows(*leg) == Names{ "hip hip" });
    BOOST_CHECK_EQUAL(binds(*other).size(), 3U);
    BOOST_CHECK_EQUAL(leg->geometry()->groups().size(), 3U);
    command.undo();
    BOOST_CHECK(follows(*leg) == (Names{ "hip hip", "knee knee", "foot foot" }));
    BOOST_CHECK(near(*leg, shown));
    BOOST_CHECK_EQUAL(v3d::editor::command::Remove(scene, { other }).lost(), "");
}

/**
 * A mesh copied with its skeleton follows the copy of it. One copied alone, or with a few of its
 * joints, follows the originals of the rest.
 **/
BOOST_FIXTURE_TEST_CASE(a_copied_mesh_follows_the_joints_copied_with_it, Bench) {
    done(Change::bind(subject(), joints));
    const auto copied = [this](const v3d::editor::scene::Items& items) {
        const boost::shared_ptr<v3d::editor::command::Insert> command = v3d::editor::command::duplicate(scene, items);
        BOOST_REQUIRE(command);
        command->redo();
        return command;
    };
    const auto copy = [this]() { return v3d::editor::scene::item::as<Mesh>(scene->selection().front()); };
    copied({ leg, joints[0] });
    BOOST_CHECK(follows(*copy()) == (Names{ "hip hip.001", "knee knee.001", "foot foot.001" }));
    BOOST_CHECK(copy()->deformers().deformers().front().skinning.binds[1].matrix == binds(*leg)[1].matrix);
    joints[0]->translation(up);
    BOOST_CHECK(near(*copy(), still));
    BOOST_CHECK(near(*leg, { up, up, up, up }));

    copied({ leg });
    BOOST_CHECK(follows(*copy()) == (Names{ "hip hip", "knee knee", "foot foot" }));
    copied({ leg, joints[2] });
    BOOST_CHECK(follows(*copy()) == (Names{ "hip hip", "knee knee", "foot foot.002" }));
}

/**
 * What cannot be bound or mapped is refused, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_bound_is_refused, Bench) {
    const std::int64_t next = scene->nextDocumentId();
    BOOST_CHECK_EQUAL(refused(Change::bind(subject(), {})), "bind skin: joints to follow are named or selected, and there were none");
    BOOST_CHECK_EQUAL(refused(Change::bind({ .scene = scene, .mesh = boost::make_shared<Mesh>(leg->geometry()) }, joints)), "bind skin: a mesh of the scene is given");
    const boost::shared_ptr<Joint> loose = boost::make_shared<Joint>();
    loose->name("loose");
    BOOST_CHECK_EQUAL(refused(Change::bind(subject(), { joints[0], loose })), "bind skin: loose is not a joint of the scene");
    BOOST_CHECK_EQUAL(refused(Change::unbind(subject())), "unbind skin: Leg has no skin");
    joints[1]->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(refused(Change::bind(subject(), joints)), "bind skin: Leg cannot be bound where it or knee is scaled to nothing");
    joints[1]->scale(glm::vec3(1.0F));
    BOOST_CHECK_EQUAL(scene->nextDocumentId(), next);
    BOOST_CHECK(leg->deformers().empty());

    done(Change::bind(subject(), joints));
    BOOST_CHECK_EQUAL(refused(Change::map(subject(), "tail", joints[0])), "map skin group: Leg has no weight group called tail");
    v3d::editor::test::deformable(scene.get());
    done(v3d::editor::command::Deform::add(scene, leg, "turn", ""));
    BOOST_CHECK_EQUAL(refused(Change::unbind({ .scene = scene, .mesh = leg, .deformer = "Turn" })), "unbind skin: Turn is not a skin");
    BOOST_CHECK_EQUAL(refused(Change::unbind({ .scene = scene, .mesh = leg, .deformer = "Fold" })), "unbind skin: Leg has no deformer called Fold");
    done(v3d::editor::command::Deform::add(scene, leg, "skin", ""));
    BOOST_CHECK_EQUAL(refused(Change::unbind(subject())), "unbind skin: Leg has several skins, so name one");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
