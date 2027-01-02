/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Transform.h>
#include <api/animation/Curve.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Profile.h>
#include <api/type/Transform.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/game/Shapes.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/constraint/Hold.h>
#include <vertical3d/tests/support/Limb.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::constraint {
namespace {

constexpr float CLOSE = 1e-4F;

/**
 * An arm whose hips are keyed, with a goal and a pole. reach() has IK hold its wrist on the goal.
 **/
struct Reach {
    Reach() {
        goal->translation(glm::vec3(3.5F, 1.25F, 0.5F));
        pole->translation(glm::vec3(3.0F, -4.0F, 1.0F));
        v3d::animation::Curve slide;
        slide.set(1.0F, 0.0F);
        slide.set(9.0F, 1.0F);
        BOOST_REQUIRE(scene->curve(limb.spine->id(), "translation.x", slide));
    }

    boost::shared_ptr<item::Group> group(const std::string& name) const {
        const boost::shared_ptr<item::Group> made = boost::make_shared<item::Group>();
        made->name(name);
        scene->add(made);
        return made;
    }

    std::int64_t reach() const {
        return test::constrain(scene.get(), { .name = "Arm", .kind = kindNamed("ik"), .items = { limb.shoulder->documentId(), limb.elbow->documentId() },
            .target = goal->documentId(), .pole = pole->documentId() });
    }

    /**
     * Give each joint the place a frame shows it at as its own, and take the constraints away.
     **/
    void bake(int frame) const {
        const evaluation::Evaluation shown = scene->evaluate(static_cast<float>(frame));
        BOOST_REQUIRE(scene->constraints(List()).has_value());
        for (const boost::shared_ptr<item::Joint>& each : { limb.shoulder, limb.elbow }) {
            each->placement(item::fromRest(each->rest(), shown.stands(*each)));
        }
    }

    /**
     * The picture moya makes of a frame, from before the arm.
     **/
    boost::shared_ptr<v3d::image::Image> rendered(int frame) const {
        scene->frame(frame);
        v3d::type::camera::Profile view("view");
        view.eye(glm::vec3(4.0F, 0.5F, 12.0F));
        view.lookat(glm::vec3(4.0F, 0.5F, 0.0F));
        view.fov(40.0F);
        view.clipping(glm::vec2(0.1F, 100.0F));
        RenderSettings settings;
        settings.size = glm::uvec2(64U, 64U);
        settings.samples = 4;
        render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
        delegate.render(*scene, view, settings);
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (delegate.status().state == render::Delegate::State::Rendering && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
        return delegate.picture(render::Delegate::Channel::Beauty);
    }

    boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    test::Limb limb = test::Limb(scene);
    boost::shared_ptr<item::Group> goal = group("Goal");
    boost::shared_ptr<item::Group> pole = group("Pole");
};

/**
 * How many pixels of two pictures are not alike.
 **/
std::size_t unlike(v3d::image::Image& first, v3d::image::Image& second) {
    constexpr int ALIKE = 12;
    BOOST_REQUIRE(first.width() == second.width() && first.height() == second.height() && first.bpp() == second.bpp());
    const std::size_t bytes = first.bpp() / 8U;
    std::size_t count = 0;
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(first.width()) * first.height(); pixel++) {
        bool apart = false;
        for (std::size_t each = pixel * bytes; each < (pixel + 1) * bytes; each++) {
            apart = apart || std::abs(static_cast<int>(first.data()[each]) - static_cast<int>(second.data()[each])) > ALIKE;
        }
        count += apart ? 1U : 0U;
    }
    return count;
}

/** How far apart two matrices are, by the column that is the most so. **/
float apart(const glm::mat4& first, const glm::mat4& second) {
    float most = 0.0F;
    for (int column = 0; column < 4; column++) {
        most = std::max(most, glm::distance(first[column], second[column]));
    }
    return most;
}

/** A joint of a skeleton with a pose, from where an item's own values have it stand. **/
void joint(const item::Item& item, std::int32_t parent, v3d::animation::Skeleton* skeleton, v3d::animation::Pose* pose) {
    const v3d::type::Transform stands = scene::pose(item).stands();
    skeleton->joints.push_back({ .parent = parent });
    pose->joints.push_back({ .translation = stands.position, .rotation = stands.rotation, .scale = stands.scale });
}

BOOST_AUTO_TEST_SUITE(constraint_solved_test)

/**
 * IK keeps the end of an arm on its goal while what the arm hangs from moves. The views, the
 * preview of a game and moya all show the skin that the solved joints bend.
 **/
BOOST_AUTO_TEST_CASE(ik_holds_an_end_as_its_root_moves) {
    const Reach held;
    const std::vector<glm::vec3> loose = held.limb.points();
    held.reach();
    for (int frame = 1; frame <= 9; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            held.scene->frame(frame);
            BOOST_CHECK_SMALL(glm::distance(held.limb.at(*held.limb.wrist), held.limb.at(*held.goal)), CLOSE);
        }
    }

    held.scene->frame(5);
    const std::vector<glm::vec3> shown = held.limb.points();
    BOOST_CHECK_GT(test::apart(shown, loose), 0.5F);
    game::Shapes shapes;
    const evaluation::Evaluation& game = shapes.of(*held.scene);
    BOOST_CHECK(game.shape(*held.limb.sleeve).source.game);
    std::vector<glm::vec3> played = deform::pointsOf(*game.shape(*held.limb.sleeve).geometry);
    for (glm::vec3& point : played) {
        point = glm::vec3(game.placed(held.limb.sleeve->id()).world * glm::vec4(point, 1.0F));
    }
    BOOST_CHECK_SMALL(test::apart(played, shown), CLOSE);

    const Reach baked;
    baked.reach();
    baked.bake(5);
    const Reach apart;
    const boost::shared_ptr<v3d::image::Image> picture = held.rendered(5);
    BOOST_CHECK_LE(unlike(*picture, *baked.rendered(5)), 8U);
    BOOST_CHECK_GT(unlike(*picture, *apart.rendered(5)), 100U);
}

/**
 * Each kind puts its items where the engine's constraint puts the joints of a skeleton made by
 * hand, with the same numbers.
 **/
BOOST_AUTO_TEST_CASE(places_are_those_of_a_skeleton_made_by_hand) {
    namespace engine = v3d::animation::constraint;
    const Reach arm;
    const test::Limb& limb = arm.limb;
    v3d::animation::Skeleton bare;
    v3d::animation::Pose pose;
    joint(*limb.spine, -1, &bare, &pose);
    joint(*limb.shoulder, 0, &bare, &pose);
    joint(*limb.elbow, 1, &bare, &pose);
    joint(*arm.goal, -1, &bare, &pose);
    joint(*arm.pole, -1, &bare, &pose);
    const std::array<boost::shared_ptr<item::Item>, 5> items = { limb.spine, limb.shoulder, limb.elbow, arm.goal, arm.pole };
    const auto check = [&](const std::string& kind, const Constraint& wanted, const boost::shared_ptr<const engine::Solver>& solver) {
        BOOST_TEST_CONTEXT(kind) {
            BOOST_REQUIRE(arm.scene->constraints(List()).has_value());
            test::constrain(arm.scene.get(), wanted);
            v3d::animation::Skeleton skeleton = bare;
            skeleton.constraints.push_back(solver);
            v3d::animation::Solved solved;
            v3d::animation::solve(skeleton, pose, &solved);
            const evaluation::Evaluation shown = arm.scene->evaluate();
            float moved = 0.0F;
            for (std::size_t each = 0; each < items.size(); each++) {
                BOOST_CHECK_SMALL(apart(shown.placed(items[each]->id()).world, solved.world(each)), CLOSE);
                moved = std::max(moved, apart(shown.placed(items[each]->id()).local, shown.pose(*items[each]).stands().matrix()));
            }
            BOOST_CHECK_GT(moved, 0.1F);
        }
    };
    const glm::vec3 tip(2.0F, 0.0F, 0.0F);
    const std::int64_t goal = arm.goal->documentId();
    const std::int64_t pole = arm.pole->documentId();
    const std::int64_t shoulder = limb.shoulder->documentId();
    const std::int64_t elbow = limb.elbow->documentId();
    check("ik of two", { .name = "A", .kind = kindNamed("ik"), .numbers = { { "weight", 0.75F }, { "softness", 0.2F } }, .items = { shoulder, elbow },
        .target = goal, .pole = pole },
        boost::make_shared<engine::Ik>(engine::Ik::Settings{ .first = 1, .second = 2, .target = 3, .pole = 4, .tip = tip, .weight = 0.75F, .softness = 0.2F }));
    check("ik of three", { .name = "A", .kind = kindNamed("ik"), .items = { limb.spine->documentId(), shoulder, elbow }, .target = goal },
        boost::make_shared<engine::ChainIk>(engine::ChainIk::Settings{ .joints = { 0, 1, 2 }, .target = 3, .tip = tip }));
    check("aim", { .name = "A", .kind = kindNamed("aim"), .numbers = { { "axis.x", 1.0F }, { "axis.z", 0.0F } }, .items = { shoulder }, .target = goal, .pole = pole },
        boost::make_shared<engine::Ik>(engine::Ik::Settings{ .first = 1, .target = 3, .pole = 4, .side = glm::vec3(0.0F, 1.0F, 0.0F), .tip = glm::vec3(1.0F, 0.0F, 0.0F) }));
    check("parent", { .name = "A", .kind = kindNamed("parent"),
        .numbers = { { "weight", 0.5F }, { "weight.translation.y", 0.0F }, { "offset.translation.x", 2.0F }, { "offset.rotation.z", 90.0F } }, .items = { elbow }, .target = goal },
        boost::make_shared<engine::Transform>(engine::Transform::Settings{ .joints = { 2 }, .target = 3, .weight = 0.5F, .translation = glm::vec3(1.0F, 0.0F, 1.0F),
            .offset = { .translation = glm::vec3(2.0F, 0.0F, 0.0F), .rotation = glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F)) } }));
}

/**
 * Of two constraints on one item the later goes on from where the earlier put it, by its weight. In
 * the other order the other one decides.
 **/
BOOST_AUTO_TEST_CASE(the_later_constraint_goes_on_from_the_earlier) {
    const Reach arm;
    arm.goal->translation(glm::vec3(8.0F, 0.0F, 0.0F));
    arm.pole->translation(glm::vec3(0.0F, 8.0F, 0.0F));
    const boost::shared_ptr<item::Group> cup = arm.group("Cup");
    test::hold(arm.scene.get(), *cup, *arm.goal);
    const std::int64_t partly = test::hold(arm.scene.get(), *cup, *arm.pole, 0.25F);
    BOOST_CHECK_SMALL(glm::distance(arm.limb.at(*cup), glm::vec3(6.0F, 2.0F, 0.0F)), CLOSE);
    List list = arm.scene->constraints();
    BOOST_REQUIRE(list.reorder(partly, 0));
    BOOST_REQUIRE(arm.scene->constraints(list).has_value());
    BOOST_CHECK_SMALL(glm::distance(arm.limb.at(*cup), glm::vec3(8.0F, 0.0F, 0.0F)), CLOSE);
}

/**
 * Items that are not joints are solved too. A camera looks at a group, and a cup stays at a hand
 * beneath a group scaled unevenly and turned, whether the cup is beneath it or not.
 **/
BOOST_AUTO_TEST_CASE(any_item_follows_through_a_shear) {
    const Reach arm;
    const boost::shared_ptr<item::Camera> camera = boost::make_shared<item::Camera>();
    arm.scene->add(camera);
    camera->translation(glm::vec3(1.0F, 6.0F, 9.0F));
    test::constrain(arm.scene.get(), { .name = "Look", .kind = kindNamed("aim"), .items = { camera->documentId() }, .target = arm.goal->documentId() });
    const auto looks = [&]() {
        const glm::mat4 world = arm.scene->evaluate().placed(camera->id()).world;
        return glm::dot(glm::normalize(glm::vec3(world * glm::vec4(0.0F, 0.0F, -1.0F, 0.0F))), glm::normalize(arm.limb.at(*arm.goal) - glm::vec3(world[3])));
    };
    BOOST_CHECK_GT(looks(), 1.0F - 1e-5F);
    arm.goal->translation(glm::vec3(-5.0F, 1.0F, 2.0F));
    BOOST_CHECK_GT(looks(), 1.0F - 1e-5F);

    const boost::shared_ptr<item::Group> body = arm.group("Body");
    body->scale(glm::vec3(3.0F, 1.0F, 0.5F));
    body->rotation(test::Limb::turn(50.0F));
    BOOST_REQUIRE(arm.scene->parent(arm.limb.spine->id(), body->id()));
    const boost::shared_ptr<item::Group> cup = arm.group("Cup");
    test::hold(arm.scene.get(), *cup, *arm.limb.wrist);
    const auto follows = [&]() {
        const evaluation::Evaluation shown = arm.scene->evaluate();
        const evaluation::Placed placed = shown.placed(cup->id());
        BOOST_CHECK_SMALL(glm::distance(placed.world[3], shown.placed(arm.limb.wrist->id()).world[3]), CLOSE);
        BOOST_CHECK_SMALL(apart(placed.world, placed.parent * placed.local), CLOSE);
    };
    follows();
    arm.limb.elbow->rotation(test::Limb::turn(-60.0F));
    follows();
    BOOST_REQUIRE(arm.scene->parent(cup->id(), body->id()));
    follows();
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::editor::scene::constraint
