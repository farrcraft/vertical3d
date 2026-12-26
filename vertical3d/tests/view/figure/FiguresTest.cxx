/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/view/figure/Depth.h>
#include <vertical3d/src/view/figure/Facing.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Outline.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cmath>
#include <cstddef>
#include <optional>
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

namespace {

namespace figure = v3d::editor::view::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::animation::rig::Part;
using v3d::editor::test::CutOut;
using v3d::editor::test::half;
using v3d::editor::test::plain;
using v3d::editor::view::ViewPort;

constexpr glm::u8vec4 WHITE(255U);

/**
 * A body with an arm before it, whose image is clear above the line from its upper left corner to
 * its lower right.
 **/
struct Dressed : CutOut {
    Dressed() :
        CutOut("figures"),
        arm(joint("arm", root)) {
        image("body.png", plain(WHITE));
        image("arm.png", half(WHITE));
        arm->pose({ .own = { .translation = glm::vec2(1.0F, 0.0F) } });
        slot("body", *root, "body.png", { .size = glm::vec2(2.0F) });
        slot("arm", *arm, "arm.png", { .size = glm::vec2(1.0F) });
    }

    const figure::Posed& posed() {
        const std::vector<figure::Posed>& all = figures->of(scene);
        BOOST_REQUIRE_EQUAL(all.size(), 1U);
        return all.front();
    }

    std::optional<std::size_t> hit(const glm::vec2& point) {
        return figure::partAt(posed(), point, &figures->images());
    }

    boost::shared_ptr<flat::Joint> arm;
};

/**
 * A free perspective view of a wide window.
 **/
boost::shared_ptr<ViewPort> wide() {
    const boost::shared_ptr<ViewPort> view = boost::make_shared<ViewPort>("Perspective", v3d::type::camera::Profile("Perspective"));
    view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 200.0F));
    return view;
}

/**
 * Where a view shows a world point, in pixels, with its depth.
 **/
glm::vec3 seen(const v3d::type::camera::Camera& camera, const glm::vec3& point) {
    int viewport[4] = { 0, 0, 400, 200 };
    return camera.project(point, viewport);
}

BOOST_AUTO_TEST_SUITE(view_figures_test)

/**
 * A click passes through the clear half of the arm to the body behind it, and through the clear
 * corner past the body to nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_finds_the_part_in_front_that_is_not_clear, Dressed) {
    BOOST_CHECK(hit(glm::vec2(0.0F)) == std::optional<std::size_t>(0U));
    BOOST_CHECK(hit(glm::vec2(0.7F, -0.3F)) == std::optional<std::size_t>(1U));
    BOOST_CHECK(hit(glm::vec2(1.3F, -0.4F)) == std::optional<std::size_t>(1U));
    BOOST_CHECK(hit(glm::vec2(0.95F, 0.4F)) == std::optional<std::size_t>(0U));
    BOOST_CHECK(!hit(glm::vec2(1.4F, 0.4F)));
    BOOST_CHECK(!hit(glm::vec2(1.6F, 0.0F)));
    BOOST_CHECK(posed().jointOf(posed().parts[1]) == arm);

    // the part goes with its joint
    arm->pose({ .own = { .translation = glm::vec2(-1.0F, 3.0F) } });
    BOOST_CHECK(hit(glm::vec2(-1.3F, 2.7F)) == std::optional<std::size_t>(1U));
    BOOST_CHECK(!hit(glm::vec2(1.3F, -0.4F)));
}

/**
 * A slot too faint to see is clear. An image that cannot be read is hit all over, as it is drawn.
 **/
BOOST_FIXTURE_TEST_CASE(a_faint_slot_is_clear_and_a_missing_image_is_not, Dressed) {
    slot("mist", *root, "body.png", { .translation = glm::vec2(5.0F, 0.0F), .size = glm::vec2(1.0F) }, { .colour = glm::vec4(1.0F, 1.0F, 1.0F, 0.02F) });
    slot("lost", *root, "lost.png", { .translation = glm::vec2(8.0F, 0.0F), .size = glm::vec2(1.0F) });
    BOOST_CHECK(!hit(glm::vec2(5.0F, 0.0F)));
    BOOST_CHECK(hit(glm::vec2(8.4F, 0.4F)) == std::optional<std::size_t>(3U));
    BOOST_CHECK_EQUAL(reports.size(), 1U);
}

/**
 * A clip lets the parts after it be hit only where it lets them show, until it ends. The last
 * triangle of a mesh is the one in front.
 **/
BOOST_FIXTURE_TEST_CASE(a_clip_and_a_mesh_are_hit_where_they_show, Dressed) {
    figure::Posed clipped = posed();
    Part start;
    start.kind = Part::Kind::ClipStart;
    start.positions = { glm::vec2(-0.5F), glm::vec2(0.5F, -0.5F), glm::vec2(0.5F), glm::vec2(-0.5F, 0.5F) };
    Part end;
    end.kind = Part::Kind::ClipEnd;
    Part mesh = clipped.parts[0];
    mesh.kind = Part::Kind::Mesh;
    mesh.indices = { 0, 1, 2 };
    clipped.parts = { start, clipped.parts[0], end, mesh };
    const auto at = [&](const glm::vec2& point) { return figure::partAt(clipped, point, &figures->images()); };
    BOOST_CHECK(at(glm::vec2(-0.2F, 0.3F)) == std::optional<std::size_t>(1U));
    BOOST_CHECK(!at(glm::vec2(-0.8F, 0.3F)));
    BOOST_CHECK(at(glm::vec2(0.8F, -0.3F)) == std::optional<std::size_t>(3U));
    clipped.parts[0].outside = true;
    BOOST_CHECK(!at(glm::vec2(-0.2F, 0.3F)));
    BOOST_CHECK(at(glm::vec2(-0.8F, 0.3F)) == std::optional<std::size_t>(1U));
}

/**
 * A hidden figure is not shown, and a hidden joint leaves only its own parts out. The figures are
 * worked out again only when the scene changes.
 **/
BOOST_FIXTURE_TEST_CASE(what_is_hidden_is_left_out, Dressed) {
    BOOST_CHECK_EQUAL(posed().parts.size(), 2U);
    BOOST_CHECK(&figures->of(scene) == &figures->of(scene));
    // what is beneath a hidden joint is hidden with it
    root->shown({ .views = false });
    BOOST_CHECK(posed().parts.empty());
    root->shown({});
    arm->shown({ .views = false });
    BOOST_CHECK_EQUAL(posed().parts.size(), 1U);
    figure->shown({ .views = false });
    BOOST_CHECK(figures->of(scene).empty());
}

/**
 * A move toward the eye changes no point's place on the screen, only its depth.
 **/
BOOST_FIXTURE_TEST_CASE(a_step_toward_the_eye_changes_only_depth, Dressed) {
    const boost::shared_ptr<ViewPort> view = wide();
    for (const bool orthographic : { true, false }) {
        BOOST_TEST_CONTEXT("orthographic " << orthographic) {
            v3d::type::camera::Profile& profile = view->camera()->profile();
            profile.orthographic(orthographic);
            profile.eye(glm::vec3(3.0F, 4.0F, 5.0F));
            profile.lookat(glm::vec3(0.0F));
            view->camera()->createProjection();
            view->camera()->createView();
            const glm::vec3 point(0.4F, -0.3F, 0.2F);
            const glm::vec3 before = seen(*view->camera(), point);
            const glm::vec3 one = seen(*view->camera(), glm::vec3(figure::toward(*view->camera(), figure::PARTS) * glm::vec4(point, 1.0F)));
            const glm::vec3 two = seen(*view->camera(), glm::vec3(figure::toward(*view->camera(), figure::OVER_PARTS) * glm::vec4(point, 1.0F)));
            BOOST_CHECK_SMALL(glm::distance(glm::vec2(before), glm::vec2(two)), 0.02F);
            BOOST_CHECK_LT(one.z, before.z);
            BOOST_CHECK_LT(two.z, one.z);
        }
    }
}

/**
 * The outline of a selected joint is round its own part alone, and a figure's is round every part.
 **/
BOOST_FIXTURE_TEST_CASE(what_is_selected_is_outlined, Dressed) {
    scene.deselect();
    const auto ends = [this]() {
        v3d::render::realtime::canvas::Line lines;
        figure::outline(figures->of(scene), glm::mat4(1.0F), glm::vec4(1.0F), &lines);
        return lines.vertices().size();
    };
    BOOST_CHECK_EQUAL(ends(), 0U);
    arm->selected(true);
    const std::size_t one = ends();
    BOOST_CHECK_GT(one, 0U);
    arm->selected(false);
    figure->selected(true);
    BOOST_CHECK_EQUAL(ends(), 2 * one);
}

/**
 * A view faces a turned figure along its plane, with its y up and every part in the view. One that
 * faces along z is known for the Front view's.
 **/
BOOST_FIXTURE_TEST_CASE(a_view_faces_a_figure, Dressed) {
    BOOST_CHECK(figure::facesFront(posed()));
    figure->translation(glm::vec3(3.0F, -2.0F, 1.0F));
    figure->rotation(glm::quat(glm::radians(glm::vec3(20.0F, 130.0F, 45.0F))));
    figure->scale(glm::vec3(2.0F));
    BOOST_CHECK(!figure::facesFront(posed()));
    const boost::shared_ptr<ViewPort> view = wide();
    BOOST_REQUIRE(figure::face(view.get(), posed()));
    BOOST_CHECK(view->camera()->orthographic());

    const auto across = [&](const glm::vec2& point) { return seen(*view->camera(), glm::vec3(posed().world * glm::vec4(point, 0.0F, 1.0F))); };
    const glm::vec3 origin = across(glm::vec2(0.0F));
    const glm::vec3 right = across(glm::vec2(1.0F, 0.0F));
    const glm::vec3 above = across(glm::vec2(0.0F, 1.0F));
    // the figure's x runs right and its y up the screen, and it is as wide as it is high
    BOOST_CHECK_GT(right.x, origin.x + 10.0F);
    BOOST_CHECK_SMALL(right.y - origin.y, 0.1F);
    BOOST_CHECK_SMALL(above.x - origin.x, 0.1F);
    BOOST_CHECK_CLOSE(std::abs(above.y - origin.y), right.x - origin.x, 0.5F);
    BOOST_CHECK_SMALL(right.z - origin.z, 1e-4F);
    for (const Part& part : posed().parts) {
        for (const glm::vec2& position : part.positions) {
            const glm::vec3 place = across(position);
            BOOST_CHECK(place.x > 0.0F && place.x < 400.0F && place.y > 0.0F && place.y < 200.0F && place.z > 0.0F && place.z < 1.0F);
        }
    }

    figure->scale(glm::vec3(0.0F));
    BOOST_CHECK(!figure::face(view.get(), posed()));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
