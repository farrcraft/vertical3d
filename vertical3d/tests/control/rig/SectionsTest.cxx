/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Influence.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/control/rig/Pane.h>
#include <vertical3d/tests/support/Arms.h>

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::weight::brush::Brush;
using v3d::editor::view::weight::Shown;
using Names = std::vector<std::string>;

/**
 * The Mesh tab of a strip in the groups arm.L and arm.R, with the brush of an editor.
 **/
struct Bench : v3d::editor::test::Pane {
    Bench() :
        Pane("v3d_weight_sections"),
        strip(v3d::editor::test::arms(document->scene())),
        shown(boost::make_shared<Shown>()),
        brush(boost::make_shared<v3d::editor::tool::WeightBrush>(v3d::editor::tool::WeightBrush::Parts{ .scene = document->scene(),
            .commands = document->history(), .shown = shown, .refuse = [](const std::string& /*reason*/) {} })) {
        editor.weights(shown, brush);
        editor.commands([this](const std::string& name) { ran.push_back(name); });
        look = [this]() {
            std::ostringstream made;
            for (const std::string& group : strip->geometry()->groups()) {
                made << group << ", ";
            }
            for (v3d::brep::Index point = 0; point < strip->geometry()->vertexCount(); point++) {
                made << " " << weight(point, 0) << " " << weight(point, 1);
            }
            return made.str();
        };
        select("Arms");
        click(at("Mesh", "Item"));
    }

    float weight(v3d::brep::Index point, v3d::brep::Index group) const {
        const auto* const weights = strip->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        const auto found = std::ranges::find((*weights)[point], group, &v3d::brep::weight::Influence::group);
        return found == (*weights)[point].end() ? 0.0F : found->weight;
    }

    void point(const glm::vec3& place) {
        document->scene()->components().select(strip->id(), v3d::editor::scene::item::Component::Vertex, v3d::editor::test::pointAt(*strip, place), true);
        frame({});
    }

    v3d::brep::Index middle() const {
        return v3d::editor::test::pointAt(*strip, glm::vec3(2.0F, 0.0F, 0.0F));
    }

    boost::shared_ptr<v3d::editor::scene::item::Mesh> strip;
    boost::shared_ptr<Shown> shown;
    boost::shared_ptr<v3d::editor::tool::WeightBrush> brush;
    Names ran;  /**< the commands the panel ran **/
};

BOOST_AUTO_TEST_SUITE(weight_sections_test)

/**
 * A click on a group chooses the one that is shown and painted. A click on its lock keeps its
 * weights from the brush, and another lets them go. Neither is a change of the scene.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_is_chosen_and_locked, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK(!wrote("Name"));
    click(at("arm.R", "Weight Groups"));
    BOOST_CHECK_EQUAL(shown->group, "arm.R");
    BOOST_CHECK(wrote("Name"));
    click(end("arm.L", "Weight Groups"));
    BOOST_TEST(brush->painting().locked == Names{ "arm.L" }, boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(shown->group, "arm.R");
    click(end("arm.L", "Weight Groups"));
    BOOST_CHECK(brush->painting().locked.empty());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * A group is added, named and removed, each as one change. The new one is chosen, a new name keeps
 * the choice and the lock, and the one in the place of a removed one is chosen.
 **/
BOOST_FIXTURE_TEST_CASE(groups_are_added_named_and_removed, Bench) {
    one("add weight group", [this]() { click(at("Add Group", "Weight Groups")); });
    BOOST_REQUIRE_EQUAL(strip->geometry()->groups().size(), 3U);
    BOOST_CHECK_EQUAL(shown->group, strip->geometry()->groups().back());
    click(at("arm.L", "Weight Groups"));
    click(end("arm.L", "Weight Groups"));
    one("rename weight group", [this]() {
        click(at("Name", "Weight Groups"));
        BOOST_REQUIRE(layer.typing());
        layer.press("end");
        BOOST_CHECK(layer.typed("x"));
        layer.press("return");
        frame({});
        frame({});
    });
    BOOST_CHECK_EQUAL(strip->geometry()->groups().front(), "arm.Lx");
    BOOST_CHECK_EQUAL(shown->group, "arm.Lx");
    BOOST_TEST(brush->painting().locked == Names{ "arm.Lx" }, boost::test_tools::per_element());
    one("remove weight group", [this]() { click(at("Remove Group", "Weight Groups")); });
    BOOST_CHECK_EQUAL(strip->geometry()->groups().size(), 2U);
    BOOST_CHECK_EQUAL(shown->group, "arm.R");
}

/**
 * The selected points' weights are shown by group, and a drag sets them as one change. The other
 * group takes the difference. A weight that is dragged to 0 on the way keeps its row.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_set, Bench) {
    BOOST_CHECK(wrote("No point is"));
    point(glm::vec3(2.0F, 0.0F, 0.0F));
    BOOST_CHECK(wrote("1 point"));
    one("set weights", [this]() { drag(at("arm.L", "Point Weights"), { 10.0F, 25.0F }); });
    BOOST_CHECK_GT(weight(middle(), 0), 0.5F);
    BOOST_CHECK_CLOSE(weight(middle(), 0) + weight(middle(), 1), 1.0F, 0.01F);
    one("set weights", [this]() { drag(at("arm.L", "Point Weights"), { -4000.0F, -4001.0F }); });
    BOOST_CHECK_EQUAL(weight(middle(), 0), 0.0F);
    BOOST_CHECK(wrote("arm.L"));
    const float before = weight(middle(), 0);
    drag(at("arm.L", "Point Weights"), { -4000.0F, 10.0F });
    BOOST_CHECK_GE(weight(middle(), 0), before);
}

/**
 * Several points take the number shown, which starts at their mean and follows the cursor. A point
 * whose only group it is keeps its weight of one. The points of a face are its corners.
 **/
BOOST_FIXTURE_TEST_CASE(several_points_are_set, Bench) {
    point(glm::vec3(1.0F, 0.0F, 0.0F));
    point(glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK(wrote("2 points"));
    one("set weights", [this]() { drag(at("arm.R", "Point Weights"), { 10.0F, 20.0F }); });
    const v3d::brep::Index left = v3d::editor::test::pointAt(*strip, glm::vec3(1.0F, 0.0F, 0.0F));
    const v3d::brep::Index right = v3d::editor::test::pointAt(*strip, glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK_CLOSE(weight(left, 1), 0.7F, 0.01F);
    BOOST_CHECK_EQUAL(weight(right, 1), 1.0F);
    document->scene()->components().clear();
    document->scene()->components().select(strip->id(), v3d::editor::scene::item::Component::Face, 0, true);
    frame({});
    BOOST_CHECK(wrote("4 points"));
}

/**
 * A locked group's number is not dragged, and the difference of another's goes to the groups that
 * are not locked. A brush that leaves the sums as they fall leaves them here too.
 **/
BOOST_FIXTURE_TEST_CASE(a_locked_group_keeps_its_weights, Bench) {
    point(glm::vec3(2.0F, 0.0F, 0.0F));
    click(end("arm.L", "Weight Groups"));
    const std::string before = look();
    drag(at("arm.L", "Point Weights"), { 10.0F, 25.0F });
    BOOST_CHECK_EQUAL(look(), before);
    click(end("arm.L", "Weight Groups"));
    click(at("Normalize", "Weight Brush"));
    BOOST_CHECK(!brush->painting().whole);
    one("set weights", [this]() { drag(at("arm.L", "Point Weights"), { -20.0F }); });
    BOOST_CHECK_LT(weight(middle(), 0), 0.5F);
    BOOST_CHECK_EQUAL(weight(middle(), 1), 0.5F);
}

/**
 * The check beside the brush runs the commands that take it up and put it down.
 **/
BOOST_FIXTURE_TEST_CASE(the_brush_is_turned_on, Bench) {
    click(at("Paint Weights", "Weight Brush"));
    brush->on(true);
    frame({});
    click(at("Paint Weights", "Weight Brush"));
    BOOST_TEST(ran == (Names{ "brush::on", "transform::select" }), boost::test_tools::per_element());
}

/**
 * Each setting of the brush is the brush's at once and is no change of the scene. A radius the
 * brush cannot have is not taken.
 **/
BOOST_FIXTURE_TEST_CASE(the_brush_is_set, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK(!wrote("Weight  "));
    pick(at("Brush", "Paint Weights"), "Replace");
    BOOST_CHECK(brush->painting().brush.kind == Brush::Kind::Replace);
    drag(at("Weight  ", "Paint Weights"), { 40.0F });
    BOOST_CHECK_LT(brush->painting().brush.weight, 0.5F);
    const float radius = brush->painting().brush.radius;
    drag(at("Radius", "Paint Weights"), { 40.0F });
    BOOST_CHECK_GT(brush->painting().brush.radius, radius);
    drag(at("Radius", "Paint Weights"), { -40000.0F });
    BOOST_CHECK_GT(brush->painting().brush.radius, 0.0F);
    drag(at("Strength", "Paint Weights"), { 40.0F });
    BOOST_CHECK_LT(brush->painting().brush.strength, 0.5F);
    pick(at("Falloff", "Paint Weights"), "Constant");
    BOOST_CHECK(brush->painting().brush.falloff == Brush::Falloff::Constant);
    click(at("Through the Mesh", "Paint Weights"));
    BOOST_CHECK(brush->painting().brush.through);
    pick(at("Mirror", "Paint Weights"), "Y");
    const auto mirror = [this]() { return brush->painting().mirror.value_or(v3d::type::geometry::Plane()); };
    BOOST_REQUIRE(brush->painting().mirror.has_value());
    BOOST_CHECK(mirror().normal() == glm::vec3(0.0F, 1.0F, 0.0F));
    drag(at("Mirror Offset", "Paint Weights"), { 50.0F });
    BOOST_CHECK_GT(mirror().distance(), 0.0F);
    pick(at("Mirror", "Paint Weights"), "None");
    BOOST_CHECK(!brush->painting().mirror.has_value());
    click(at("Limit Groups", "Paint Weights"));
    BOOST_CHECK_EQUAL(brush->painting().limit.value_or(0), static_cast<std::size_t>(Shown::LIMIT));
    drag(at("Groups to a Point", "Paint Weights"), { -4000.0F });
    BOOST_CHECK_EQUAL(brush->painting().limit.value_or(0), 1U);
    click(at("Limit Groups", "Paint Weights"));
    BOOST_CHECK(!brush->painting().limit.has_value());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
