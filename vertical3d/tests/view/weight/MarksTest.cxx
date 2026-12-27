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
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Marks.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/Arms.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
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

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
