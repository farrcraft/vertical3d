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
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/game/Shapes.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace wrap = v3d::editor::scene::deform::wrap;
using v3d::brep::Index;
using v3d::editor::scene::deform::Skinning;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::game::Shapes;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using Method = v3d::editor::scene::deform::Skinning::Method;
using Points = std::vector<glm::vec3>;

constexpr std::array<const char*, 5> GROUPS = { "A", "B", "C", "D", "E" };
constexpr float CLOSE = 1e-4F;

glm::quat turned(float degrees, const glm::vec3& axis);

/**
 * A sheet of four points called Sheet that stands apart, turned and scaled, and a chain of five
 * joints along x. Each point starts wholly in the group of the joint of its number.
 **/
struct Bench {
    Bench() {
        v3d::editor::test::deformable(&scene);
        mesh->name("Sheet");
        for (Index point = 0; point < 4; point++) {
            mesh->geometry()->vertex(point)->point(glm::vec3(static_cast<float>(point), point % 2 == 0 ? 0.5F : -0.5F, 0.25F));
        }
        for (const char* const name : GROUPS) {
            BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh->geometry(), name).has_value());
        }
        for (Index point = 0; point < 4; point++) {
            weigh(point, point, 1.0F);
        }
        mesh->placement({ .position = glm::vec3(0.5F, -2.0F, 1.0F), .rotation = turned(50.0F, glm::vec3(0.0F, 1.0F, 0.0F)), .scale = glm::vec3(0.5F, 3.0F, 2.0F) });
        scene.add(mesh);
        for (std::size_t each = 0; each < joints.size(); each++) {
            joints[each] = boost::make_shared<Joint>();
            joints[each]->name(GROUPS[each]);
            joints[each]->rest({ .position = glm::vec3(each == 0 ? 0.0F : 1.0F, 0.0F, 0.0F) });
            scene.add(joints[each]);
            if (each > 0) {
                BOOST_REQUIRE(scene.parent(joints[each]->id(), joints[each - 1]->id()));
            }
        }
    }

    void weigh(Index point, Index group, float weight) const {
        BOOST_REQUIRE(v3d::brep::weight::set(*mesh->geometry(), { point }, group, weight, {}).has_value());
    }

    /** A skin that binds a mesh to the chain as both stand now. **/
    Skinning skinning(const Mesh& bound, Method method = Method::Linear) const {
        const Evaluation shown = scene.evaluate();
        Skinning made{ .method = method };
        for (std::size_t each = 0; each < joints.size(); each++) {
            made.binds.push_back({ .group = GROUPS[each], .joint = joints[each]->documentId(),
                .matrix = glm::inverse(shown.placed(joints[each]->id()).world) * shown.placed(bound.id()).world });
        }
        return made;
    }

    /** Add a skin to the end of the mesh's stack. **/
    void bind(Method method = Method::Linear) {
        Stack stack = mesh->deformers();
        const auto id = static_cast<std::int64_t>(900 + stack.deformers().size());
        stack.add({ .id = id, .name = "Skin" + std::to_string(id), .kind = scene.kinds().named("skin"), .skinning = skinning(*mesh, method) });
        BOOST_REQUIRE(scene.deformers(mesh->id(), stack));
    }

    /** Add another deformer to the end of the mesh's stack. **/
    void add(const std::string& kind, std::int64_t id) {
        Stack stack = mesh->deformers();
        stack.add({ .id = id, .name = kind, .kind = scene.kinds().named(kind) });
        BOOST_REQUIRE(scene.deformers(mesh->id(), stack));
    }

    /** Turn and move the joints, each by another amount. **/
    void pose() const {
        joints[0]->placement({ .position = glm::vec3(0.1F, 0.0F, 0.0F), .rotation = turned(30.0F, glm::vec3(0.0F, 0.0F, 1.0F)), .scale = glm::vec3(1.0F, 1.5F, 0.75F) });
        joints[1]->placement({ .rotation = turned(100.0F, glm::vec3(0.0F, 1.0F, 0.0F)), .scale = glm::vec3(1.25F, 1.0F, 1.0F) });
        joints[3]->placement({ .position = glm::vec3(0.0F, 0.25F, 0.0F), .rotation = turned(140.0F, glm::vec3(1.0F, 0.0F, 0.0F)) });
    }

    /** Where an evaluation puts a mesh's points in the world. **/
    Points world(const Evaluation& evaluation) const {
        Points made = v3d::editor::scene::deform::pointsOf(*evaluation.shape(*mesh).geometry);
        for (glm::vec3& point : made) {
            point = glm::vec3(evaluation.placed(mesh->id()).world * glm::vec4(point, 1.0F));
        }
        return made;
    }

    Scene scene;
    boost::shared_ptr<Mesh> mesh = boost::make_shared<Mesh>(v3d::brep::plane());
    std::array<boost::shared_ptr<Joint>, 5> joints;
};

glm::quat turned(float degrees, const glm::vec3& axis) {
    return glm::angleAxis(glm::radians(degrees), axis);
}

bool near(const Points& first, const Points& second) {
    return std::ranges::equal(first, second, [](const glm::vec3& one, const glm::vec3& two) { return glm::distance(one, two) <= CLOSE; });
}

BOOST_AUTO_TEST_SUITE(game_shapes_test)

/**
 * With four joints to a point or fewer, a linear skin is the same in a game, whatever is above the
 * joints and wherever the mesh stands. The scene does not change, and the shape is another one than
 * the editor's.
 **/
BOOST_AUTO_TEST_CASE(a_linear_skin_of_four_joints_is_the_same) {
    Bench bench;
    for (Index point = 0; point < 4; point++) {
        for (Index group = 0; group < 4; group++) {
            bench.weigh(point, group, 0.1F * static_cast<float>(1 + ((point + group) % 4)));
        }
    }
    bench.bind();
    bench.pose();
    const auto before = bench.scene.revision();
    Shapes shapes;
    const Evaluation& game = shapes.of(bench.scene);
    BOOST_CHECK(before == bench.scene.revision());
    BOOST_CHECK(near(bench.world(game), bench.world(bench.scene.evaluate())));
    BOOST_CHECK_EQUAL(shapes.difference().skins, 1U);
    BOOST_CHECK_EQUAL(shapes.difference().furthest, 0.0F);
    BOOST_CHECK(shapes.difference().mesh.empty());
    BOOST_CHECK(game.shape(*bench.mesh).source.game);
    BOOST_CHECK(game.shape(*bench.mesh).source != bench.scene.evaluate().shape(*bench.mesh).source);
    BOOST_CHECK(!bench.scene.evaluate().shape(*bench.mesh).source.game);
}

/**
 * A point of five joints follows its four greatest in a game. Its place there and the distance from
 * the editor's are those worked out by hand.
 **/
BOOST_AUTO_TEST_CASE(a_fifth_joint_is_left_out) {
    Bench bench;
    for (const auto& [group, weight] : { std::pair(0, 0.4F), std::pair(1, 0.05F), std::pair(2, 0.3F), std::pair(3, 0.15F), std::pair(4, 0.1F) }) {
        bench.weigh(0, static_cast<Index>(group), weight);
    }
    bench.bind();
    const Points held = bench.world(bench.scene.evaluate());
    // each of the joints is carried 2 up by the first, and the last goes 10 along z beside that
    bench.joints[0]->translation(glm::vec3(0.0F, 2.0F, 0.0F));
    bench.joints[4]->translation(glm::vec3(0.0F, 0.0F, 10.0F));
    Shapes shapes;
    const Points game = bench.world(shapes.of(bench.scene));
    const float share = 0.1F / 0.95F;
    BOOST_CHECK_SMALL(glm::distance(game[0], held[0] + glm::vec3(0.0F, 2.0F, 10.0F * share)), CLOSE);
    BOOST_CHECK_SMALL(glm::distance(bench.world(bench.scene.evaluate())[0], held[0] + glm::vec3(0.0F, 2.0F, 1.0F)), CLOSE);
    BOOST_CHECK_SMALL(glm::distance(game[1], held[1] + glm::vec3(0.0F, 2.0F, 0.0F)), CLOSE);
    BOOST_CHECK_SMALL(shapes.difference().furthest - ((10.0F * share) - 1.0F), CLOSE);
    BOOST_CHECK_EQUAL(shapes.difference().mesh, "Sheet");
}

/**
 * A dual quaternion skin is a linear one in a game, so it is shown as the same skin set to linear.
 **/
BOOST_AUTO_TEST_CASE(a_dual_quaternion_skin_is_blended_linearly) {
    Bench bench;
    bench.weigh(2, 3, 1.0F);
    bench.bind(Method::DualQuaternion);
    bench.pose();
    Shapes shapes;
    const Points game = bench.world(shapes.of(bench.scene));
    BOOST_CHECK_GT(shapes.difference().furthest, 0.01F);
    Stack stack = bench.mesh->deformers();
    Skinning linear = stack.deformers().front().skinning;
    linear.method = Method::Linear;
    BOOST_REQUIRE(stack.follow(stack.deformers().front().id, linear));
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    BOOST_CHECK(near(game, bench.world(bench.scene.evaluate())));
}

/**
 * What runs before the skin bends the mesh first, at its numbers of the frame. It may read other
 * items, as a skin beneath a skin does. A skin with a deformer after it is not one a game plays, so
 * its mesh is as the editor shows it.
 **/
BOOST_AUTO_TEST_CASE(a_game_plays_the_skin_that_runs_last) {
    Bench bench;
    bench.bind(Method::DualQuaternion);
    bench.weigh(1, 3, 1.0F);
    bench.add("offset", 50);
    v3d::animation::Curve slide;
    slide.set(0.0F, 0.0F);
    slide.set(10.0F, 5.0F);
    BOOST_REQUIRE(bench.scene.curve(bench.mesh->id(), Stack::path(50, "x"), slide));
    bench.pose();
    bench.scene.frame(4);
    Shapes shapes;
    BOOST_CHECK(near(bench.world(shapes.of(bench.scene)), bench.world(bench.scene.evaluate())));
    BOOST_CHECK_EQUAL(shapes.difference().skins, 0U);
    BOOST_CHECK(!shapes.of(bench.scene).shape(*bench.mesh).source.game);

    bench.bind();
    bench.joints[2]->rotation(turned(70.0F, glm::vec3(0.0F, 0.0F, 1.0F)));
    BOOST_CHECK(near(bench.world(shapes.of(bench.scene)), bench.world(bench.scene.evaluate())));
    BOOST_CHECK_EQUAL(shapes.difference().skins, 1U);
    BOOST_CHECK_EQUAL(shapes.difference().furthest, 0.0F);
}

/**
 * A lattice, or the surface of another mesh, bends a mesh beneath the skin of a game as it does in
 * the editor.
 **/
BOOST_AUTO_TEST_CASE(a_lattice_and_a_wrap_bend_what_the_skin_moves) {
    Bench bench;
    const boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
    lattice->placement({ .position = glm::vec3(0.0F, -1.0F, 0.0F), .scale = glm::vec3(20.0F) });
    bench.scene.add(lattice);
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    bench.scene.add(cube);
    const Evaluation shown = bench.scene.evaluate();
    const Points held = v3d::editor::scene::deform::pointsOf(*bench.mesh->geometry());
    const auto bound = wrap::bind({ .mesh = *bench.mesh->geometry(), .points = held, .surface = *cube->geometry(),
        .matrix = glm::inverse(glm::dmat4(shown.placed(bench.mesh->id()).world)) });
    BOOST_REQUIRE(bound.has_value());
    Stack stack;
    stack.add({ .id = 60, .name = "Lattice", .kind = bench.scene.kinds().named("lattice"), .item = lattice->documentId() });
    stack.add({ .id = 61, .name = "Wrap", .kind = bench.scene.kinds().named("wrap"), .item = cube->documentId(),
        .binding = boost::make_shared<wrap::Binding>(*bound) });
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), stack));
    bench.bind();
    bench.pose();
    const Points before = bench.world(bench.scene.evaluate());

    Cage cage = lattice->cage();
    cage.offset(cage.size() - 1, glm::vec3(0.5F));
    cage.offset(cage.size() / 2, glm::vec3(0.0F, 0.1F, 0.0F));
    lattice->cage(cage);
    Shapes shapes;
    const Points bent = bench.world(bench.scene.evaluate());
    BOOST_CHECK(!near(bent, before));
    BOOST_CHECK(near(bench.world(shapes.of(bench.scene)), bent));

    cube->translation(glm::vec3(0.0F, 0.0F, 2.0F));
    BOOST_CHECK(!near(bench.world(bench.scene.evaluate()), bent));
    BOOST_CHECK(near(bench.world(shapes.of(bench.scene)), bench.world(bench.scene.evaluate())));
    BOOST_CHECK_EQUAL(shapes.difference().skins, 1U);
}

/**
 * A point that follows no joint stays with its mesh, as in the editor.
 **/
BOOST_AUTO_TEST_CASE(a_point_in_no_group_stays_with_its_mesh) {
    Bench bench;
    bench.bind();
    bench.weigh(1, 1, 0.0F);
    bench.pose();
    bench.mesh->translation(glm::vec3(4.0F, 0.0F, -3.0F));
    Shapes shapes;
    BOOST_CHECK(near(bench.world(shapes.of(bench.scene)), bench.world(bench.scene.evaluate())));
    BOOST_CHECK_EQUAL(shapes.difference().furthest, 0.0F);
}

/**
 * A skeleton is made once, and again when a joint's rest changes and not when it is posed. A shape
 * has another revision only when its points or its geometry changed.
 **/
BOOST_AUTO_TEST_CASE(a_skeleton_is_made_again_when_its_structure_changes) {
    Bench bench;
    bench.bind();
    Shapes shapes;
    const std::uint64_t first = shapes.of(bench.scene).shape(*bench.mesh).revision;
    bench.scene.frame(5);
    BOOST_CHECK_EQUAL(shapes.of(bench.scene).shape(*bench.mesh).revision, first);
    bench.pose();
    const std::uint64_t posed = shapes.of(bench.scene).shape(*bench.mesh).revision;
    BOOST_CHECK_NE(posed, first);
    BOOST_CHECK_EQUAL(shapes.made(), 1U);
    bench.joints[4]->rest({ .position = glm::vec3(3.0F, 0.0F, 0.0F) });
    BOOST_CHECK_EQUAL(shapes.of(bench.scene).shape(*bench.mesh).revision, posed);
    BOOST_CHECK_EQUAL(shapes.made(), 2U);
    bench.mesh->geometry()->touch();
    BOOST_CHECK_NE(shapes.of(bench.scene).shape(*bench.mesh).revision, posed);
    BOOST_CHECK_EQUAL(shapes.made(), 2U);
}

/**
 * A mesh the views do not show counts for nothing, and neither does a skin that is off or a mesh
 * scaled to nothing.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_not_shown_is_not_measured) {
    Bench bench;
    bench.bind(Method::DualQuaternion);
    bench.weigh(2, 3, 1.0F);
    bench.pose();
    Shapes shapes;
    shapes.of(bench.scene);
    BOOST_CHECK_EQUAL(shapes.difference().skins, 1U);
    bench.mesh->shown({ .views = false, .renders = true });
    BOOST_CHECK(!shapes.of(bench.scene).shape(*bench.mesh).source.game);
    BOOST_CHECK(shapes.difference() == v3d::editor::scene::game::Difference());
    bench.mesh->shown({ .views = true, .renders = true });
    bench.mesh->scale(glm::vec3(0.0F, 1.0F, 1.0F));
    shapes.of(bench.scene);
    BOOST_CHECK_EQUAL(shapes.difference().skins, 0U);
    bench.mesh->scale(glm::vec3(1.0F));
    Stack off = bench.mesh->deformers();
    BOOST_REQUIRE(off.enable(off.deformers().front().id, false));
    BOOST_REQUIRE(bench.scene.deformers(bench.mesh->id(), off));
    shapes.of(bench.scene);
    BOOST_CHECK_EQUAL(shapes.difference().skins, 0U);
}

/**
 * A second mesh bound to the same joints by the same matrices is one a game's skeleton holds beside
 * the first. One bound in another pose is counted.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_bound_at_another_pose_is_counted) {
    Bench bench;
    bench.bind();
    const boost::shared_ptr<Mesh> beside = boost::make_shared<Mesh>(bench.mesh->geometry());
    beside->placement(bench.mesh->placement());
    bench.scene.add(beside);
    const auto follow = [&]() {
        Stack stack;
        stack.add({ .id = 800, .name = "Skin", .kind = bench.scene.kinds().named("skin"), .skinning = bench.skinning(*beside) });
        BOOST_REQUIRE(bench.scene.deformers(beside->id(), stack));
    };
    follow();
    Shapes shapes;
    shapes.of(bench.scene);
    BOOST_CHECK_EQUAL(shapes.difference().skins, 2U);
    BOOST_CHECK_EQUAL(shapes.difference().apart, 0U);
    bench.pose();
    follow();
    shapes.of(bench.scene);
    BOOST_CHECK_EQUAL(shapes.difference().apart, 1U);
    BOOST_CHECK(near(v3d::editor::scene::deform::pointsOf(*shapes.of(bench.scene).shape(*beside).geometry),
        v3d::editor::scene::deform::pointsOf(*beside->geometry())));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
