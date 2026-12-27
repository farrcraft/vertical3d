/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::editor::scene::deform::Skinning;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::evaluation::Shape;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using v3d::editor::test::Turn;
using Method = v3d::editor::scene::deform::Skinning::Method;
using Points = std::vector<glm::vec3>;

constexpr std::array<Method, 2> METHODS = { Method::Linear, Method::DualQuaternion };

/**
 * A chain of three joints along x, and a sheet they bend.
 **/
struct Bench {
    explicit Bench(const v3d::type::Transform& placement = {}) {
        mesh->placement(placement);
        scene.add(mesh);
        for (std::size_t each = 0; each < joints.size(); each++) {
            joints[each] = boost::make_shared<Joint>();
            joints[each]->rest({ .position = glm::vec3(each == 0 ? 0.0F : 1.0F, 0.0F, 0.0F) });
            scene.add(joints[each]);
            if (each > 0) {
                BOOST_REQUIRE(scene.parent(joints[each]->id(), joints[each - 1]->id()));
            }
        }
    }

    static glm::quat turn(float degrees, const glm::vec3& axis) {
        return glm::angleAxis(glm::radians(degrees), axis);
    }

    /** A flat mesh of four points, each in the three groups A, B and C by the weights given. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - points, then their weights
    static boost::shared_ptr<BRep> sheet(const Points& points, const std::vector<glm::vec3>& weights) {
        const boost::shared_ptr<BRep> made = v3d::brep::plane();
        BOOST_REQUIRE_EQUAL(made->vertexCount(), points.size());
        for (const char* const name : { "A", "B", "C" }) {
            BOOST_REQUIRE(v3d::brep::weight::addGroup(*made, name).has_value());
        }
        for (std::size_t point = 0; point < points.size(); point++) {
            made->vertex(static_cast<Index>(point))->point(points[point]);
            for (int group = 0; group < 3; group++) {
                if (weights[point][group] > 0.0F) {
                    BOOST_REQUIRE(v3d::brep::weight::set(*made, { static_cast<Index>(point) }, static_cast<Index>(group), weights[point][group], {}).has_value());
                }
            }
        }
        made->touch();
        return made;
    }

    /** What binds a mesh to the chain as both stand now. **/
    std::vector<Skinning::Bind> binds(const Mesh& bound) const {
        const auto evaluation = scene.evaluate();
        const glm::mat4 from = evaluation.placed(bound.id()).world;
        const std::array<std::string, 3> groups = { "A", "B", "C" };
        std::vector<Skinning::Bind> made;
        made.reserve(joints.size());
        for (std::size_t each = 0; each < joints.size(); each++) {
            made.push_back({ .group = groups[each], .joint = joints[each]->documentId(),
                .matrix = glm::inverse(evaluation.placed(joints[each]->id()).world) * from });
        }
        return made;
    }

    /** Bind the mesh to the chain as both stand now. **/
    void bind(Method method) {
        Stack stack;
        stack.add({ .id = 900, .name = "Skin", .kind = scene.kinds().named("skin"), .skinning = { .method = method, .binds = binds(*mesh) } });
        BOOST_REQUIRE(scene.deformers(mesh->id(), stack));
    }

    /** Turn, move and scale every joint. **/
    void pose() const {
        joints[0]->placement({ .position = glm::vec3(0.1F, 0.0F, 0.0F), .rotation = turn(30.0F, glm::vec3(0.0F, 0.0F, 1.0F)), .scale = glm::vec3(1.0F, 1.5F, 0.75F) });
        joints[1]->placement({ .rotation = turn(100.0F, glm::vec3(0.0F, 1.0F, 0.0F)), .scale = glm::vec3(1.25F, 1.0F, 1.0F) });
        joints[2]->placement({ .position = glm::vec3(0.0F, 0.25F, 0.0F), .rotation = turn(140.0F, glm::vec3(1.0F, 0.0F, 0.0F)) });
    }

    /** The points a mesh shows, in its own space. **/
    Points shown(const Mesh& item) const {
        const Shape shape = scene.evaluate().shape(item);
        Points made;
        for (Index vertex = 0; vertex < shape.geometry->vertexCount(); vertex++) {
            made.push_back(shape.geometry->vertex(vertex)->point());
        }
        return made;
    }
    Points shown() const {
        return shown(*mesh);
    }

    /** The points the mesh shows, in the world. **/
    Points world() const {
        const glm::mat4 placed = scene.evaluate().placed(mesh->id()).world;
        Points made = shown();
        for (glm::vec3& point : made) {
            point = glm::vec3(placed * glm::vec4(point, 1.0F));
        }
        return made;
    }

    const Points held{ { 0.2F, 0.3F, -0.1F }, { 1.0F, -0.4F, 0.5F }, { 1.5F, 0.5F, 0.25F }, { 2.5F, 0.1F, -0.6F } };
    const std::vector<glm::vec3> weights{ { 0.75F, 0.25F, 0.0F }, { 0.375F, 0.5F, 0.125F }, { 0.125F, 0.375F, 0.5F }, { 0.0F, 0.25F, 0.75F } };
    boost::shared_ptr<Mesh> mesh = boost::make_shared<Mesh>(sheet(held, weights));
    std::array<boost::shared_ptr<Joint>, 3> joints;
    Scene scene;
};

/**
 * Whether two lists hold the same points, each within a distance.
 **/
bool near(const Points& first, const Points& second, float within = 1e-5F) {
    if (first.size() != second.size()) {
        return false;
    }
    for (std::size_t each = 0; each < first.size(); each++) {
        // a distance that is not a number is not near
        if (!(glm::distance(first[each], second[each]) <= within)) {
            return false;
        }
    }
    return true;
}

/**
 * A mesh that stands apart from its joints, is turned, and is longer along one axis than another.
 **/
v3d::type::Transform aside() {
    return { .position = glm::vec3(0.5F, -2.0F, 1.0F), .rotation = Bench::turn(50.0F, glm::normalize(glm::vec3(1.0F, 2.0F, 0.5F))), .scale = glm::vec3(0.5F, 3.0F, 2.0F) };
}

BOOST_AUTO_TEST_SUITE(deform_skin_test)

/**
 * A mesh is as it was modelled in the pose it was bound in, wherever the joints then stand, and
 * leaves that shape when they move.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_in_its_bind_pose_is_not_deformed) {
    for (const Method method : METHODS) {
        Bench bench(aside());
        bench.pose();
        bench.bind(method);
        BOOST_CHECK(near(bench.shown(), bench.held));
        bench.joints[1]->rotation(Bench::turn(-20.0F, glm::vec3(0.0F, 0.0F, 1.0F)));
        BOOST_CHECK(!near(bench.shown(), bench.held, 0.05F));
    }
}

/**
 * A linear skin puts each point where the engine's skeleton does. The weights are read as they are
 * held, so a point whose weights sum to less than one is still moved wholly.
 **/
BOOST_AUTO_TEST_CASE(a_linear_skin_is_what_a_game_plays) {
    Bench bench(aside());
    BOOST_REQUIRE(v3d::brep::weight::scale(*bench.mesh->geometry(), { 0, 1, 2, 3 }, 0, 0.5F, {}).has_value());
    BOOST_REQUIRE(v3d::brep::weight::scale(*bench.mesh->geometry(), { 0, 1, 2, 3 }, 1, 0.5F, {}).has_value());
    BOOST_REQUIRE(v3d::brep::weight::scale(*bench.mesh->geometry(), { 0, 1, 2, 3 }, 2, 0.5F, {}).has_value());
    bench.bind(Method::Linear);
    const std::vector<Skinning::Bind> binds = bench.mesh->deformers().deformers().front().skinning.binds;

    // the poses are keyed, so frames between the keys are held to the engine as well
    for (const boost::shared_ptr<Joint>& joint : bench.joints) {
        for (const auto& [path, value] : { std::pair("rotation.y", 80.0F), std::pair("rotation.z", -50.0F), std::pair("translation.x", 0.4F) }) {
            v3d::animation::Curve curve;
            curve.set(0.0F, 0.0F);
            curve.set(10.0F, value);
            BOOST_REQUIRE(bench.scene.curve(joint->id(), path, curve));
        }
    }
    for (const float frame : { 0.0F, 3.5F, 10.0F }) {
        const auto evaluation = bench.scene.evaluate(frame);
        v3d::animation::Skeleton skeleton;
        v3d::animation::Pose pose;
        for (std::size_t each = 0; each < bench.joints.size(); each++) {
            const v3d::type::Transform stands = evaluation.pose(*bench.joints[each]).stands();
            skeleton.joints.push_back({ .name = bench.joints[each]->name(), .parent = static_cast<std::int32_t>(each) - 1, .inverseBind = binds[each].matrix });
            pose.joints.push_back({ .translation = stands.position, .rotation = stands.rotation, .scale = stands.scale });
        }
        std::vector<glm::mat4> palette;
        v3d::animation::palette(skeleton, pose, &palette);
        const Shape shape = evaluation.shape(*bench.mesh);
        for (std::size_t point = 0; point < bench.held.size(); point++) {
            glm::vec4 expected(0.0F);
            for (int joint = 0; joint < 3; joint++) {
                expected += palette[static_cast<std::size_t>(joint)] * glm::vec4(bench.held[point], 1.0F) * bench.weights[point][joint];
            }
            const glm::vec4 found = evaluation.placed(bench.mesh->id()).world * glm::vec4(shape.geometry->vertex(static_cast<Index>(point))->point(), 1.0F);
            BOOST_CHECK_SMALL(glm::distance(found, expected), 1e-4F);
        }
    }
}

/**
 * Both methods put each point where OpenUSD does, for joints that are turned, moved, scaled and
 * sheared. The numbers are from UsdSkel.BakeSkinning, for the same joints, weights and points.
 **/
BOOST_AUTO_TEST_CASE(each_method_gives_the_points_openusd_does) {
    Bench bench;
    bench.bind(Method::Linear);
    bench.pose();
    BOOST_CHECK(near(bench.shown(), { { 0.237684F, 0.599107F, 0.131657F }, { 1.351465F, 0.1672F, 0.118487F }, { 0.995898F, 0.695892F, -0.401155F },
        { 0.558017F, 1.033988F, -1.416524F } }));
    Stack stack = bench.mesh->deformers();
    Stack dual;
    dual.add({ .id = 901, .name = "Skin", .kind = stack.deformers().front().kind,
        .skinning = { .method = Method::DualQuaternion, .binds = stack.deformers().front().skinning.binds } });
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), dual));
    BOOST_CHECK(near(bench.shown(), { { 0.092557F, 0.515318F, 0.240824F }, { 1.432145F, 0.031379F, 0.183572F }, { 1.545669F, 0.867144F, -0.445331F },
        { 0.39489F, 1.235405F, -1.409141F } }));
}

/**
 * A point halfway between two joints that twist a quarter turn apart keeps its distance from the
 * bone under dual quaternions, and loses some of it under a linear blend. A mesh that is stretched
 * along some of its axes twists as one that is not.
 **/
BOOST_AUTO_TEST_CASE(dual_quaternions_keep_the_volume_of_a_twist) {
    for (const glm::vec3& scale : { glm::vec3(1.0F), glm::vec3(2.0F, 0.25F, 5.0F) }) {
        for (const Method method : METHODS) {
            Bench bench({ .scale = scale });
            const Points ring{ { 1.5F, 1.0F, 0.0F }, { 1.5F, 0.0F, 1.0F }, { 1.5F, -1.0F, 0.0F }, { 1.5F, 0.0F, -1.0F } };
            Points points = ring;
            for (glm::vec3& point : points) {
                point /= scale;
            }
            bench.mesh->geometry(Bench::sheet(points, std::vector<glm::vec3>(4, glm::vec3(0.0F, 0.5F, 0.5F))));
            bench.bind(method);
            bench.joints[2]->rotation(Bench::turn(90.0F, glm::vec3(1.0F, 0.0F, 0.0F)));
            const Points found = bench.world();
            for (std::size_t each = 0; each < ring.size(); each++) {
                const glm::vec3 whole = Bench::turn(45.0F, glm::vec3(1.0F, 0.0F, 0.0F)) * ring[each];
                const float kept = method == Method::Linear ? std::sqrt(0.5F) : 1.0F;
                BOOST_CHECK_SMALL(glm::distance(found[each], glm::vec3(whole.x, whole.y * kept, whole.z * kept)), 1e-5F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(two_items_of_one_geometry_follow_two_skeletons) {
    Bench bench;
    bench.bind(Method::Linear);
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(bench.mesh->geometry());
    const boost::shared_ptr<Joint> own = boost::make_shared<Joint>();
    bench.scene.add(other);
    bench.scene.add(own);
    Stack stack;
    stack.add({ .id = 901, .name = "Skin", .kind = bench.scene.kinds().named("skin"),
        .skinning = { .binds = { { .group = "A", .joint = own->documentId() }, { .group = "B", .joint = own->documentId() }, { .group = "C", .joint = own->documentId() } } } });
    BOOST_REQUIRE(bench.scene.deformers(other->id(), stack));

    own->translation(glm::vec3(0.0F, 0.0F, 7.0F));
    BOOST_CHECK(near(bench.shown(), bench.held));
    Points moved = bench.held;
    for (glm::vec3& point : moved) {
        point.z += 7.0F;
    }
    BOOST_CHECK(near(bench.shown(*other), moved));
    bench.pose();
    BOOST_CHECK(!near(bench.shown(), bench.held, 0.1F));
    BOOST_CHECK(near(bench.shown(*other), moved));
}

/**
 * A joint beneath the mesh it bends is no cycle, and moving the mesh carries both, which leaves the
 * points where they were in the mesh.
 **/
BOOST_AUTO_TEST_CASE(a_joint_can_be_beneath_the_mesh_it_bends) {
    Bench bench;
    BOOST_REQUIRE(bench.scene.parent(bench.joints[0]->id(), bench.mesh->id()));
    bench.bind(Method::Linear);
    bench.pose();
    const Points posed = bench.shown();
    BOOST_CHECK(!near(posed, bench.held, 0.1F));
    bench.mesh->placement(aside());
    BOOST_CHECK(near(bench.shown(), posed));
}

/**
 * What moves, turns or scales the mesh and its joints together leaves the points as they are in the
 * mesh. What moves the mesh alone leaves them where they are in the world.
 **/
BOOST_AUTO_TEST_CASE(the_points_do_not_depend_on_where_the_mesh_is) {
    for (const Method method : METHODS) {
        Bench bench({ .scale = glm::vec3(1.0F, 2.0F, 0.5F) });
        const boost::shared_ptr<Group> character = boost::make_shared<Group>();
        bench.scene.add(character);
        BOOST_REQUIRE(bench.scene.parent(bench.mesh->id(), character->id()));
        BOOST_REQUIRE(bench.scene.parent(bench.joints[0]->id(), character->id()));
        bench.bind(method);
        bench.pose();
        const Points posed = bench.shown();
        character->placement(aside());
        BOOST_CHECK(near(bench.shown(), posed, 2e-5F));

        const Points stood = bench.world();
        bench.mesh->translation(glm::vec3(4.0F, -1.0F, 2.0F));
        bench.mesh->rotation(Bench::turn(75.0F, glm::vec3(0.0F, 1.0F, 0.0F)));
        BOOST_CHECK(near(bench.world(), stood, 5e-5F));
    }
}

/**
 * A frame that moves no joint keeps the shape's revision, and one that does has another.
 **/
BOOST_AUTO_TEST_CASE(a_frame_that_moves_no_joint_keeps_the_revision) {
    Bench bench;
    bench.bind(Method::DualQuaternion);
    v3d::animation::Curve curve;
    curve.set(5.0F, 0.0F);
    curve.set(10.0F, 45.0F);
    BOOST_REQUIRE(bench.scene.curve(bench.joints[1]->id(), "rotation.z", curve));
    const auto revision = [&bench](float frame) { return bench.scene.evaluate(frame).shape(*bench.mesh).revision; };
    const std::uint64_t still = revision(1.0F);
    BOOST_CHECK_EQUAL(revision(4.0F), still);
    BOOST_CHECK(revision(7.0F) != still);

    // an item the skin does not follow leaves it as well
    const std::uint64_t bent = revision(12.0F);
    const boost::shared_ptr<Joint> other = boost::make_shared<Joint>();
    bench.scene.add(other);
    other->translation(glm::vec3(3.0F));
    BOOST_CHECK_EQUAL(revision(12.0F), bent);
}

/**
 * A skin takes the points the deformer before it left, and leaves its own to the one after it.
 **/
BOOST_AUTO_TEST_CASE(a_skin_runs_in_its_place_in_the_stack) {
    Bench bench;
    bench.mesh->geometry(Bench::sheet(bench.held, std::vector<glm::vec3>(4, glm::vec3(1.0F, 0.0F, 0.0F))));
    bench.bind(Method::Linear);
    const glm::vec3 by(0.0F, 3.0F, 0.0F);
    bench.joints[0]->translation(by);
    Stack stack = bench.mesh->deformers();
    stack.add({ .id = 901, .name = "Turn", .kind = boost::make_shared<Turn>() });
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    Points after = bench.held;
    Points before = bench.held;
    for (std::size_t each = 0; each < bench.held.size(); each++) {
        after[each] = Turn::by(90.0F) * (bench.held[each] + by);
        before[each] = (Turn::by(90.0F) * bench.held[each]) + by;
    }
    BOOST_CHECK(near(bench.shown(), after));
    BOOST_REQUIRE(stack.move(901, 0));
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    BOOST_CHECK(near(bench.shown(), before));

    // one that is off moves nothing
    BOOST_REQUIRE(stack.enable(900, false));
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    for (std::size_t each = 0; each < bench.held.size(); each++) {
        BOOST_CHECK_SMALL(glm::distance(bench.shown()[each], Turn::by(90.0F) * bench.held[each]), 1e-5F);
    }
}

/**
 * A joint the scene does not have leaves its share to the point's other joints, and has it again
 * once it is back. A point with no other joint is not moved, and neither is one in no group.
 **/
BOOST_AUTO_TEST_CASE(a_missing_joint_leaves_its_share_to_the_others) {
    for (const Method method : METHODS) {
        Bench bench;
        bench.mesh->geometry(Bench::sheet(bench.held, { { 0.5F, 0.0F, 0.5F }, { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F } }));
        bench.bind(method);
        const glm::vec3 up(0.0F, 2.0F, 0.0F);
        const glm::vec3 side(0.0F, 0.0F, 4.0F);
        bench.joints[0]->translation(up);
        bench.joints[2]->translation(side);
        const Points both{ bench.held[0] + up + (side * 0.5F), bench.held[1] + up + side, bench.held[2], bench.held[3] + up };
        BOOST_CHECK(near(bench.shown(), both));

        const boost::shared_ptr<Joint> last = bench.joints[2];
        BOOST_REQUIRE(bench.scene.remove(last->id()));
        BOOST_CHECK(near(bench.shown(), { bench.held[0] + up, bench.held[1], bench.held[2], bench.held[3] + up }));

        bench.scene.add(last);
        BOOST_REQUIRE(bench.scene.parent(last->id(), bench.joints[1]->id()));
        BOOST_CHECK(near(bench.shown(), both));

        // a group the geometry does not have is skipped too
        BOOST_REQUIRE(v3d::brep::weight::renameGroup(*bench.mesh->geometry(), 2, "Other").has_value());
        bench.mesh->geometry()->touch();
        BOOST_CHECK(near(bench.shown(), { bench.held[0] + up, bench.held[1], bench.held[2], bench.held[3] + up }));
    }
}

/**
 * A skin that is saved before a joint in a document finds the joint once it is added.
 **/
BOOST_AUTO_TEST_CASE(a_joint_added_after_its_mesh_is_found) {
    Bench bench;
    bench.bind(Method::Linear);
    const boost::shared_ptr<Joint> late = boost::make_shared<Joint>();
    late->documentId(500);
    late->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    const boost::shared_ptr<Mesh> early = boost::make_shared<Mesh>(Bench::sheet(bench.held, std::vector<glm::vec3>(4, glm::vec3(1.0F, 0.0F, 0.0F))));
    Stack stack;
    stack.add({ .id = 901, .name = "Skin", .kind = bench.scene.kinds().named("skin"), .skinning = { .binds = { { .group = "A", .joint = 500 } } } });
    early->deformers(stack);
    bench.scene.add(early);
    BOOST_CHECK(near(bench.shown(*early), bench.held));
    bench.scene.add(late);
    BOOST_CHECK_CLOSE(bench.shown(*early).front().x, bench.held.front().x + 1.0F, 0.001F);
}

/**
 * A joint squashed to nothing gathers its points at the joint, and one mirrored mirrors them. A
 * mesh with no size shows no point that is not a number.
 **/
BOOST_AUTO_TEST_CASE(a_scale_of_zero_or_below_gives_points) {
    for (const Method method : METHODS) {
        Bench bench;
        bench.mesh->geometry(Bench::sheet(bench.held, std::vector<glm::vec3>(4, glm::vec3(0.0F, 1.0F, 0.0F))));
        bench.bind(method);
        for (const glm::vec3& scale : { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(-1.0F, 1.0F, 1.0F) }) {
            const glm::quat rotation = Bench::turn(35.0F, glm::vec3(0.0F, 0.6F, 0.8F));
            bench.joints[1]->placement({ .rotation = rotation, .scale = scale });
            Points expected = bench.held;
            for (glm::vec3& point : expected) {
                point = glm::vec3(1.0F, 0.0F, 0.0F) + (rotation * (scale * (point - glm::vec3(1.0F, 0.0F, 0.0F))));
            }
            BOOST_CHECK(near(bench.shown(), expected));
        }
        bench.mesh->scale(glm::vec3(1.0F, 0.0F, 1.0F));
        BOOST_CHECK(near(bench.shown(), bench.held));
    }
}

/**
 * A new skin follows nothing, and a mesh with no weights is not moved.
 **/
BOOST_AUTO_TEST_CASE(a_skin_with_nothing_to_follow_moves_nothing) {
    Bench bench;
    Stack stack;
    stack.add({ .id = 900, .name = "Skin", .kind = bench.scene.kinds().named("skin") });
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    bench.pose();
    BOOST_CHECK(bench.shown() == bench.held);

    const boost::shared_ptr<Mesh> bare = boost::make_shared<Mesh>(v3d::brep::cube());
    bench.scene.add(bare);
    Stack bound;
    bound.add({ .id = 901, .name = "Skin", .kind = bench.scene.kinds().named("skin"), .skinning = { .binds = bench.binds(*bench.mesh) } });
    BOOST_REQUIRE(bench.scene.deformers(bare->id(), bound));
    BOOST_CHECK(bench.shown(*bare).front() == bare->geometry()->vertex(0)->point());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
