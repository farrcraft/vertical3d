/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Profile.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>
#include <vertical3d/src/view/weight/Marks.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/Arms.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace weight = v3d::editor::view::weight;
using v3d::editor::test::pointAt;

/**
 * Whether a mark of a colour is drawn about a place, and none of any other colour.
 **/
bool marked(const v3d::render::realtime::canvas::Line& canvas, const glm::vec3& place, const glm::vec4& colour) {
    bool found = false;
    for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
        const glm::vec3 apart = glm::vec3(vertex.position) - place;
        if (std::max({ std::abs(apart.x), std::abs(apart.y), std::abs(apart.z) }) < 0.1F) {
            if (vertex.colour != colour) {
                return false;
            }
            found = true;
        }
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(weight_marks_test)

/**
 * A point in no group and one in more than the limit are each marked in a colour of their own,
 * where the mesh's deformers leave them. No other point is.
 **/
BOOST_AUTO_TEST_CASE(points_that_need_work_are_marked) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::test::arms(scene);
    v3d::render::realtime::canvas::Line canvas;
    weight::mark(*scene, {}, &canvas);
    BOOST_CHECK(canvas.vertices().empty());

    // the points in the middle are in two groups, and are shown halfway between the two joints
    weight::mark(*scene, { .limit = 1 }, &canvas);
    BOOST_CHECK(marked(canvas, glm::vec3(2.0F, 1.5F, 0.0F), weight::CROWDED));
    BOOST_CHECK(marked(canvas, glm::vec3(2.0F, 2.5F, 0.0F), weight::CROWDED));
    const std::size_t box = canvas.vertices().size() / 2;

    BOOST_REQUIRE(v3d::brep::weight::set(*mesh->geometry(), { pointAt(*mesh, glm::vec3(0.0F)) }, 0, 0.0F, {}).has_value());
    canvas.clear();
    weight::mark(*scene, { .limit = 0 }, &canvas);
    BOOST_CHECK(marked(canvas, glm::vec3(0.0F), weight::UNWEIGHTED));
    BOOST_CHECK_EQUAL(canvas.vertices().size(), box);
}

/**
 * A point of a figure's mesh that no bound group has, and one in more groups than the limit, are
 * each marked where the joints bend it. A mesh bound to nothing has none marked.
 **/
BOOST_AUTO_TEST_CASE(points_of_a_figures_mesh_are_marked) {
    namespace command = v3d::editor::command::figure;
    namespace flat = v3d::editor::scene::item::flat;
    v3d::editor::test::CutOut cut("marks");
    const boost::shared_ptr<flat::Joint> arm = cut.joint("arm", cut.root);
    cut.slot("sleeve", *cut.root, "sleeve.png", { .size = glm::vec2(2.0F) });
    // the case's scene, which outlives the commands
    const command::Change::Subject sleeve{ .scene = boost::shared_ptr<v3d::editor::scene::Scene>(boost::shared_ptr<void>(), &cut.scene), .figure = cut.figure,
        .slot = "sleeve", .region = "sleeve" };
    const auto done = [](const command::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    const auto geometry = [&cut]() -> v3d::brep::BRep& { return *cut.figure->setup().attachments.front().geometry(); };
    const auto marks = [&cut](const weight::Shown& shown) {
        v3d::render::realtime::canvas::Line canvas;
        weight::mark(cut.figures->of(cut.scene), shown, glm::mat4(1.0F), &canvas);
        return canvas;
    };
    done(command::makeMesh(sleeve, { .points = { { -1.0F, -1.0F }, { 1.0F, -1.0F }, { 1.0F, 1.0F }, { -1.0F, 1.0F } } }));
    BOOST_CHECK(marks({}).vertices().empty());
    done(command::bindRegion(sleeve, { cut.root, arm }));
    done(command::weighRegion(sleeve, { .points = { 0, 1 }, .joint = cut.root, .weight = 1.0F }));
    done(command::weighRegion(sleeve, { .points = { 2 }, .joint = arm, .weight = 1.0F }));
    done(command::weighRegion(sleeve, { .points = { 3 }, .joint = arm, .weight = 0.5F }));
    BOOST_CHECK(marks({}).vertices().empty());

    arm->pose({ .own = { .translation = glm::vec2(4.0F, 0.0F) } });
    cut.figure->translation(glm::vec3(0.0F, 0.0F, 3.0F));
    const v3d::render::realtime::canvas::Line crowded = marks({ .limit = 1 });
    BOOST_CHECK(marked(crowded, glm::vec3(1.0F, 1.0F, 3.0F), weight::CROWDED));
    const std::size_t box = crowded.vertices().size();
    BOOST_CHECK(marks({ .limit = 0 }).vertices().empty());

    // a group that follows no joint is no weight here. The point stays with the slot's joint
    const std::expected<v3d::brep::Index, v3d::type::Failure> loose = v3d::brep::weight::addGroup(geometry(), "loose");
    BOOST_REQUIRE(loose.has_value());
    BOOST_REQUIRE(v3d::brep::weight::set(geometry(), { 0 }, *v3d::brep::weight::groupNamed(geometry(), "root"), 0.0F, {}).has_value());
    BOOST_REQUIRE(v3d::brep::weight::set(geometry(), { 0 }, *loose, 1.0F, {}).has_value());
    const v3d::render::realtime::canvas::Line unweighted = marks({});
    BOOST_CHECK(marked(unweighted, glm::vec3(-1.0F, -1.0F, 3.0F), weight::UNWEIGHTED));
    BOOST_CHECK_EQUAL(unweighted.vertices().size(), box);

    done(command::unbindRegion(sleeve));
    BOOST_CHECK(marks({ .limit = 1 }).vertices().empty());
}

/**
 * A figure's mesh is shown by the chosen group alone, so it is not coloured by another. With none
 * chosen it is shown by its only one.
 **/
BOOST_AUTO_TEST_CASE(a_figures_mesh_is_shown_by_no_other_group) {
    v3d::brep::BRep mesh;
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "arm").has_value());
    BOOST_CHECK(!weight::Shown{ .group = "hand" }.ofFigure(mesh).has_value());
    BOOST_CHECK(weight::Shown{ .group = "arm" }.ofFigure(mesh) == std::optional<v3d::brep::Index>(0));
    BOOST_CHECK(weight::Shown{}.ofFigure(mesh) == std::optional<v3d::brep::Index>(0));
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "leg").has_value());
    BOOST_CHECK(!weight::Shown{}.ofFigure(mesh).has_value());
}

/**
 * A view that shows figures shows their weights as it does those of meshes, whether or not it shows
 * meshes too.
 **/
BOOST_AUTO_TEST_CASE(a_view_shows_the_weights_of_figures) {
    using v3d::editor::view::ViewPort;
    ViewPort view("view", v3d::type::camera::Profile("view"));
    weight::Shown shown;
    BOOST_CHECK(!shown.inFigures(view));
    view.show(ViewPort::SHOW_MESH, false);
    view.show(ViewPort::SHOW_WEIGHTS, true);
    BOOST_CHECK(shown.inFigures(view));
    view.show(ViewPort::SHOW_FIGURE, false);
    BOOST_CHECK(!shown.inFigures(view));
    view.show(ViewPort::SHOW_FIGURE, true);
    view.show(ViewPort::SHOW_WEIGHTS, false);
    shown.brushing = true;
    BOOST_CHECK(shown.inFigures(view));
    view.display().shading = v3d::editor::view::Shading::Rendered;
    BOOST_CHECK(!shown.inFigures(view));
}

/**
 * A mesh is shown by the chosen group, or by its only one when it does not have that. A mesh with
 * several and not the chosen one is not shown by any.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_is_shown_by_the_chosen_group) {
    v3d::brep::BRep mesh;
    const weight::Shown shown{ .group = "hand" };
    BOOST_CHECK(!shown.of(mesh).has_value());
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "arm").has_value());
    BOOST_CHECK(shown.of(mesh) == std::optional<v3d::brep::Index>(0));
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "leg").has_value());
    BOOST_CHECK(!shown.of(mesh).has_value());
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "hand").has_value());
    BOOST_CHECK(shown.of(mesh) == std::optional<v3d::brep::Index>(2));
}

/**
 * A view shows weights once it is told to, and a rendered one never does.
 **/
BOOST_AUTO_TEST_CASE(a_view_shows_weights_when_told_to) {
    using v3d::editor::view::ViewPort;
    ViewPort view("view", v3d::type::camera::Profile("view"));
    BOOST_CHECK(!view.visible().weights);
    view.show(ViewPort::SHOW_WEIGHTS, true);
    BOOST_CHECK(view.visible().weights);
    view.display().shading = v3d::editor::view::Shading::Rendered;
    BOOST_CHECK(!view.visible().weights);
}

/**
 * A view that shows meshes shows weights while a brush is on, unless it is rendered.
 **/
BOOST_AUTO_TEST_CASE(a_view_shows_weights_while_a_brush_is_on) {
    using v3d::editor::view::ViewPort;
    ViewPort view("view", v3d::type::camera::Profile("view"));
    weight::Shown shown;
    BOOST_CHECK(!shown.in(view));
    view.show(ViewPort::SHOW_WEIGHTS, true);
    BOOST_CHECK(shown.in(view));
    view.show(ViewPort::SHOW_WEIGHTS, false);
    shown.brushing = true;
    BOOST_CHECK(shown.in(view));
    view.show(ViewPort::SHOW_MESH, false);
    BOOST_CHECK(!shown.in(view));
    view.show(ViewPort::SHOW_MESH, true);
    view.display().shading = v3d::editor::view::Shading::Rendered;
    BOOST_CHECK(!shown.in(view));
}

/**
 * A brush is drawn as a ring as wide as it reaches and one inside it for its strength, flat on the
 * surface. A brush with no strength has one ring.
 **/
BOOST_AUTO_TEST_CASE(a_brush_is_drawn_as_two_rings) {
    const glm::vec3 middle(1.0F, 2.0F, 3.0F);
    for (const glm::vec3& normal : { glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 0.6F, -0.8F) }) {
        v3d::render::realtime::canvas::Line canvas;
        weight::draw({ .middle = middle, .normal = normal, .radius = 2.0F, .strength = 0.25F }, &canvas);
        std::size_t outer = 0;
        for (const v3d::render::realtime::canvas::Line::Vertex& vertex : canvas.vertices()) {
            const glm::vec3 apart = glm::vec3(vertex.position) - middle;
            BOOST_CHECK_SMALL(glm::dot(apart, normal), 1.0e-5F);
            const bool wide = glm::length(apart) > 1.0F;
            BOOST_CHECK_CLOSE(glm::length(apart), wide ? 2.0F : 0.5F, 0.01F);
            outer += wide ? 1 : 0;
        }
        BOOST_CHECK_GT(outer, 0U);
        BOOST_CHECK_EQUAL(canvas.vertices().size(), 2 * outer);
        canvas.clear();
        weight::draw({ .middle = middle, .normal = normal, .radius = 2.0F, .strength = 0.0F }, &canvas);
        BOOST_CHECK_EQUAL(canvas.vertices().size(), outer);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
