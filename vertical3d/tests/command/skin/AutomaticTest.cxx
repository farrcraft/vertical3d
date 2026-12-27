/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <numeric>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace skin = v3d::editor::command::skin;
using v3d::brep::Index;
using v3d::editor::command::weight::Change;
using v3d::editor::scene::item::Joint;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using Points = std::vector<Index>;
// a point's weight in each group
using Weights = std::vector<std::vector<float>>;

/**
 * A flat mesh called Leg, of a strip three long and a patch apart from it, which stands two above
 * its own origin. A chain of three joints along the middle of the strip, called hip, knee and foot,
 * and a joint called tail far from both.
 **/
struct Bench {
    Bench() {
        std::vector<std::vector<glm::vec3>> loops;
        const auto square = [&loops](float x) {
            const float low = -2.25F;
            const float high = -1.75F;
            loops.push_back({ { x, low, 0.0F }, { x + 0.5F, low, 0.0F }, { x + 0.5F, high, 0.0F }, { x, high, 0.0F } });
        };
        for (int each = 0; each < 6; each++) {
            square(static_cast<float>(each) * 0.5F);
        }
        square(5.0F);
        const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(loops), v3d::brep::build::Options{});
        BOOST_REQUIRE(made.has_value());
        leg = boost::make_shared<Mesh>(made->mesh);
        leg->name("Leg");
        leg->translation(glm::vec3(0.0F, 2.0F, 0.0F));
        scene->add(leg);
        for (const char* const name : { "hip", "knee", "foot" }) {
            const boost::shared_ptr<Joint> joint = joined(name, glm::vec3(joints.empty() ? 0.0F : 1.0F, 0.0F, 0.0F));
            if (!joints.empty()) {
                BOOST_REQUIRE(scene->parent(joint->id(), joints.back()->id()));
            }
            joints.push_back(joint);
        }
        for (Index point = 0; point < leg->geometry()->vertexCount(); point++) {
            (leg->geometry()->vertex(point)->point().x < 4.0F ? strip : patch).push_back(point);
        }
        BOOST_REQUIRE_EQUAL(strip.size(), 14U);
        BOOST_REQUIRE_EQUAL(patch.size(), 4U);
    }

    boost::shared_ptr<Joint> joined(const std::string& name, const glm::vec3& place) const {
        const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
        joint->name(name);
        joint->rest({ .position = place });
        scene->add(joint);
        return joint;
    }

    skin::Change::Subject subject() const {
        return { .scene = scene, .mesh = leg };
    }

    Points all() const {
        Points points(leg->geometry()->vertexCount());
        std::iota(points.begin(), points.end(), 0);
        return points;
    }

    /** Do a change that was made, and changes something. **/
    template <typename T>
    static auto done(const T& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(!(*made)->empty(), (*made)->said());
        (*made)->redo();
        return *made;
    }

    std::string refused(const skin::Weighing& weighing) const {
        const Change::Made made = skin::automatic(subject(), weighing);
        return made ? std::string() : made.error().reason;
    }

    Weights weights() const {
        const v3d::brep::BRep& geometry = *leg->geometry();
        Weights made(geometry.vertexCount());
        for (Index point = 0; point < geometry.vertexCount(); point++) {
            for (Index group = 0; group < geometry.groups().size(); group++) {
                made[point].push_back(v3d::brep::weight::weightOf(geometry, point, group));
            }
        }
        return made;
    }

    /** Put points wholly in one group. **/
    void put(const Points& points, Index group) const {
        for (Index each = 0; each < leg->geometry()->groups().size(); each++) {
            BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), points, each, each == group ? 1.0F : 0.0F, {}).has_value());
        }
        leg->geometry()->touch();
    }

    float x(Index point) const {
        return leg->geometry()->vertex(point)->point().x;
    }

    boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    boost::shared_ptr<Mesh> leg;
    std::vector<boost::shared_ptr<Joint>> joints;
    Points strip;
    Points patch;
};

bool near(float one, float other) {
    return std::abs(one - other) < 1e-5F;
}

float sum(const std::vector<float>& weights) {
    return std::accumulate(weights.begin(), weights.end(), 0.0F);
}

BOOST_AUTO_TEST_SUITE(skin_automatic_test)

/**
 * Binding blends the joints by distance through the mesh. It names a joint outside the mesh, and
 * counts the points no joint reaches, which are in no group and do not move. Undo takes it back.
 **/
BOOST_FIXTURE_TEST_CASE(a_bind_weighs_by_distance, Bench) {
    joints.push_back(joined("tail", glm::vec3(0.0F, 9.0F, 0.0F)));
    const boost::shared_ptr<skin::Change> bound = done(skin::Change::bind(subject(), joints));
    BOOST_CHECK_EQUAL(bound->said(),
        "bound Leg to 4 joints, and weighed 14 vertices. Joints outside the mesh: tail. No joint reaches 4 vertices through the mesh");
    const Weights made = weights();
    for (const Index point : strip) {
        BOOST_TEST_CONTEXT(point) {
            BOOST_CHECK(near(sum(made[point]), 1.0F));
            BOOST_CHECK_EQUAL(made[point][3], 0.0F);
            if (x(point) == 1.0F) {
                BOOST_CHECK(std::abs(made[point][0] - made[point][1]) < 0.02F);
                BOOST_CHECK(made[point][0] > 0.4F);
            }
            if (x(point) == 0.0F) {
                BOOST_CHECK(made[point][0] > 0.95F);
            }
            if (x(point) == 1.5F) {
                BOOST_CHECK(made[point][1] > made[point][0] && made[point][0] > 0.0F);
            }
        }
    }
    for (const Index point : patch) {
        BOOST_CHECK_EQUAL(sum(made[point]), 0.0F);
    }
    joints[0]->translation(glm::vec3(0.0F, 3.0F, 0.0F));
    const auto shape = scene->evaluate().shape(*leg);
    BOOST_CHECK(near(shape.geometry->vertex(strip.front())->point().y, leg->geometry()->vertex(strip.front())->point().y + 3.0F));
    BOOST_CHECK(shape.geometry->vertex(patch.front())->point() == leg->geometry()->vertex(patch.front())->point());
    bound->undo();
    BOOST_CHECK(leg->geometry()->groups().empty());
}

/**
 * How weights are spread is a setting of the bind. A bind that cannot weigh is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_bind_takes_how_weights_spread, Bench) {
    const boost::shared_ptr<skin::Change> wide = done(skin::Change::bind(subject(), joints, { .falloff = 1.0F }));
    const Weights soft = weights();
    wide->undo();
    done(skin::Change::bind(subject(), joints));
    BOOST_CHECK(soft[strip.front()][0] < weights()[strip.front()][0]);
    const skin::Change::Made made = skin::Change::bind({ .scene = scene, .mesh = leg }, { joined("pole", glm::vec3(0.0F)) }, { .resolution = 0 });
    BOOST_REQUIRE(!made.has_value());
    BOOST_CHECK_EQUAL(made.error().reason, "bind skin: the grid's resolution is 0: expected 1 to 256");
}

/**
 * Weighed again in another pose, points have the weights the bind gave them, since the joints are
 * measured where they were then. Only the points given change. Undo and redo go both ways.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_weighed_again_in_any_pose, Bench) {
    done(skin::Change::bind(subject(), joints));
    const Weights bound = weights();
    put(strip, 2);
    const Weights painted = weights();
    joints[0]->translation(glm::vec3(0.0F, 7.0F, 0.0F));
    joints[1]->translation(glm::vec3(0.0F, 0.0F, 4.0F));
    leg->scale(glm::vec3(3.0F, 1.0F, 1.0F));

    const Points some(strip.begin(), strip.begin() + 5);
    done(skin::automatic(subject(), { .points = some }))->undo();
    BOOST_CHECK(weights() == painted);
    const boost::shared_ptr<Change> whole = done(skin::automatic(subject(), { .points = some }));
    BOOST_CHECK_EQUAL(whole->name(), "weigh by joints");
    BOOST_CHECK_EQUAL(whole->said(), "weighed 5 vertices of Leg by joints");
    for (std::size_t each = 0; each < strip.size(); each++) {
        const std::vector<float>& expected = each < some.size() ? bound[strip[each]] : painted[strip[each]];
        for (std::size_t group = 0; group < expected.size(); group++) {
            BOOST_CHECK(near(weights()[strip[each]][group], expected[group]));
        }
    }
    done(skin::automatic(subject(), { .points = all() }));
    const Change::Made same = skin::automatic(subject(), { .points = all() });
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
    BOOST_CHECK_EQUAL((*same)->said(),
        "weigh by joints: the weights are as they were asked to be already. No joint reaches 4 vertices through the mesh");
}

/**
 * A bone to a joint the skin does not follow runs to where that joint stands from its parent.
 **/
BOOST_FIXTURE_TEST_CASE(a_bone_runs_to_a_joint_that_is_not_followed, Bench) {
    joints[2]->rest({ .position = glm::vec3(0.25F, 0.0F, 0.0F) });
    done(skin::Change::bind(subject(), { joints[0], joints[1] }));
    const Weights bound = weights();
    put(strip, 0);
    joints[0]->translation(glm::vec3(0.0F, 7.0F, 0.0F));
    done(skin::automatic(subject(), { .points = strip }));
    for (const Index point : strip) {
        BOOST_CHECK(near(weights()[point][1], bound[point][1]));
        // the knee's bone is a quarter long, so the hip has a share at the far end of the strip
        BOOST_CHECK(x(point) < 3.0F || weights()[point][0] > 0.15F);
    }
}

/**
 * A locked group keeps its weights, and the joints share what it leaves.
 **/
BOOST_FIXTURE_TEST_CASE(a_locked_group_is_left_alone, Bench) {
    done(skin::Change::bind(subject(), joints));
    put(strip, 0);
    BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), strip, 0, 0.25F, {}).has_value());
    leg->geometry()->touch();
    done(skin::automatic(subject(), { .points = strip, .locked = { "hip" } }));
    for (const std::vector<float>& each : { weights()[strip.front()], weights()[strip.back()] }) {
        BOOST_CHECK_EQUAL(each[0], 0.25F);
        BOOST_CHECK(near(sum(each), 1.0F));
    }
}

/**
 * Groups that are named are weighed, and the skin's others share the rest in the proportions they
 * had. Where a point is in none of those, they are weighed too.
 **/
BOOST_FIXTURE_TEST_CASE(named_groups_are_weighed, Bench) {
    done(skin::Change::bind(subject(), joints));
    const Weights bound = weights();
    put(strip, 2);
    const Points mixed(strip.begin(), strip.begin() + 7);
    BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), mixed, 0, 0.2F, {}).has_value());
    BOOST_REQUIRE(v3d::brep::weight::set(*leg->geometry(), mixed, 2, 0.6F, {}).has_value());
    leg->geometry()->touch();
    done(skin::automatic(subject(), { .points = strip, .groups = { "knee" } }));
    const Weights made = weights();
    for (std::size_t each = 0; each < strip.size(); each++) {
        const std::vector<float>& point = made[strip[each]];
        BOOST_CHECK(near(point[1], bound[strip[each]][1]));
        BOOST_CHECK(near(sum(point), 1.0F));
        BOOST_CHECK(near(point[2], point[0] * 3.0F) == (each < mixed.size()));
    }
    // points in no other group of the skin
    put(strip, 1);
    done(skin::automatic(subject(), { .points = strip, .groups = { "knee" } }));
    for (const Index point : strip) {
        BOOST_CHECK(near(weights()[point][0], bound[point][0]));
        BOOST_CHECK(near(weights()[point][2], bound[point][2]));
    }
}

/**
 * Two groups that follow one joint share what it would have alone.
 **/
BOOST_FIXTURE_TEST_CASE(two_groups_of_a_joint_share_its_weight, Bench) {
    done(skin::Change::bind(subject(), { joints[0], joints[1] }));
    const Weights bound = weights();
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*leg->geometry(), "shin").has_value());
    leg->geometry()->touch();
    done(skin::Change::map(subject(), "shin", joints[1]));
    done(skin::automatic(subject(), { .points = strip }));
    for (const Index point : strip) {
        BOOST_CHECK(near(weights()[point][0], bound[point][0]));
        BOOST_CHECK(near(weights()[point][1], bound[point][1] / 2.0F));
        BOOST_CHECK(near(weights()[point][2], bound[point][1] / 2.0F));
    }
}

/**
 * What cannot be weighed is refused, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_weighed_is_refused, Bench) {
    BOOST_CHECK_EQUAL(refused({ .points = strip }), "weigh by joints: Leg has no skin");
    done(skin::Change::bind(subject(), joints));
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*leg->geometry(), "spare").has_value());
    const Weights before = weights();
    BOOST_CHECK_EQUAL(refused({ .points = strip, .groups = { "arm" } }), "weigh by joints: there is no weight group called arm");
    BOOST_CHECK_EQUAL(refused({ .points = strip, .locked = { "arm" } }), "weigh by joints: there is no weight group called arm");
    BOOST_CHECK_EQUAL(refused({ .points = strip, .groups = { "spare" } }), "weigh by joints: the weight group spare follows no joint of the skin");
    BOOST_CHECK_EQUAL(refused({ .points = strip, .groups = { "hip" }, .locked = { "hip" } }), "weigh by joints: the weight group hip is locked");
    BOOST_CHECK_EQUAL(refused({ .points = strip, .locked = { "hip", "knee", "foot" } }),
        "weigh by joints: there is no joint whose weight group can change");
    BOOST_CHECK_EQUAL(refused({ .points = patch }), "weigh by joints: no vertex could be weighed. No joint reaches 4 vertices through the mesh");
    BOOST_CHECK(weights() == before);
    done(skin::Change::unbind(subject()));
    BOOST_CHECK_EQUAL(refused({ .points = strip }), "weigh by joints: the skin follows no joint");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
