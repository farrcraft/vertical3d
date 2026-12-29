/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/CameraProfiles.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>

#include <fstream>
#include <sstream>
#include <string>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

BOOST_AUTO_TEST_CASE(viewport_look_test) {
    v3d::type::camera::Profile start("Perspective");
    start.orthographic(false);
    v3d::editor::view::ViewPort view("Perspective", start);
    view.resize(glm::vec4(10.0F, 20.0F, 400.0F, 200.0F));
    const boost::shared_ptr<v3d::type::camera::Camera> camera = view.camera();

    v3d::type::camera::Profile front("Front");
    front.orthographic(true);
    front.eye(glm::vec3(0.0F, 0.0F, 10.0F));
    front.lookat(glm::vec3(0.0F));
    front.pixelAspect(1.33F);
    view.look(front);

    // the view shows the new profile through the same camera, at its own size
    BOOST_CHECK(view.camera() == camera);
    BOOST_CHECK_EQUAL(camera->profile().name(), "Front");
    BOOST_CHECK(camera->orthographic());
    BOOST_CHECK_SMALL(glm::distance(camera->profile().eye(), glm::vec3(0.0F, 0.0F, 10.0F)), 0.0001F);
    BOOST_CHECK(camera->profile().size() == glm::uvec2(400U, 200U));
    BOOST_CHECK_CLOSE(camera->profile().pixelAspect(), 2.0F, 0.0001F);
    BOOST_CHECK(view.region() == glm::vec4(10.0F, 20.0F, 400.0F, 200.0F));
}

/**
 * Each stock view the editor ships sees the world right-handed and is placed as Maya places its
 * views. Front looks from +z with x to its right, Right from +x with -z to its right, and Top
 * from +y with x to its right and -z up it. Back, Left and Bottom look the other way. A screen's
 * y runs down, so up the view is a smaller y.
 **/
BOOST_AUTO_TEST_CASE(every_stock_view_sees_as_mayas_do_test) {
    const std::ifstream cameras("data/cameras.json");
    BOOST_REQUIRE(cameras.is_open());
    std::stringstream text;
    text << cameras.rdbuf();
    v3d::engine::CameraProfiles profiles(boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(profiles.load(boost::json::parse(text.str()).as_object()));

    struct Seen {
        std::string name;
        glm::vec3 right;
        glm::vec3 up;
    };
    const Seen views[] = { { "Front", glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) },
        { "Back", glm::vec3(-1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) },
        { "Right", glm::vec3(0.0F, 0.0F, -1.0F), glm::vec3(0.0F, 1.0F, 0.0F) },
        { "Left", glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(0.0F, 1.0F, 0.0F) },
        { "Top", glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 0.0F, -1.0F) },
        { "Bottom", glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 0.0F, 1.0F) } };
    const int region[4] = { 0, 0, 400, 400 };
    for (const Seen& seen : views) {
        BOOST_TEST_CONTEXT(seen.name) {
            v3d::editor::view::ViewPort view(seen.name, profiles.get(seen.name));
            view.resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
            view.camera()->createProjection();
            view.camera()->createView();
            const glm::vec3 centre = view.camera()->project(glm::vec3(0.0F), region);
            const glm::vec3 along = view.camera()->project(seen.right, region);
            const glm::vec3 above = view.camera()->project(seen.up, region);
            BOOST_CHECK_GT(along.x, centre.x + 1.0F);
            BOOST_CHECK_SMALL(along.y - centre.y, 0.01F);
            BOOST_CHECK_LT(above.y, centre.y - 1.0F);
            BOOST_CHECK_SMALL(above.x - centre.x, 0.01F);
        }
    }
}

BOOST_AUTO_TEST_CASE(viewport_shows_cameras_and_lights_test) {
    const v3d::type::camera::Profile profile("Perspective");
    v3d::editor::view::ViewPort view("Perspective", profile);
    view.resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));

    // cameras and lights are shown from the start, as meshes are
    BOOST_CHECK(view.shows(v3d::editor::view::ViewPort::SHOW_CAMERA));
    BOOST_CHECK(view.shows(v3d::editor::view::ViewPort::SHOW_LIGHT));

    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Camera>());
    scene.add(boost::make_shared<v3d::editor::scene::item::Light>());
    view.show(v3d::editor::view::ViewPort::SHOW_GRID, false);
    const auto drawn = [&]() {
        v3d::render::realtime::canvas::Line canvas;
        view.draw(scene, &canvas);
        return canvas.vertices().size() / 2;
    };

    // a camera of eleven segments and a point light of three, each behind its own flag
    BOOST_CHECK_EQUAL(drawn(), 14U);
    view.show(v3d::editor::view::ViewPort::SHOW_CAMERA, false);
    BOOST_CHECK_EQUAL(drawn(), 3U);
    view.show(v3d::editor::view::ViewPort::SHOW_LIGHT, false);
    BOOST_CHECK_EQUAL(drawn(), 0U);
}

BOOST_AUTO_TEST_CASE(viewport_display_test) {
    const v3d::type::camera::Profile profile("Perspective");
    v3d::editor::view::ViewPort first("first", profile);
    const v3d::editor::view::ViewPort second("second", profile);

    // a view shades smooth, fills the front of a surface and leaves its back out
    BOOST_CHECK(first.display().shading == v3d::editor::view::Shading::Smooth);
    BOOST_CHECK(first.display().cull == v3d::editor::view::ViewPort::Cull::Back);
    BOOST_CHECK(first.display().front == v3d::editor::view::ViewPort::Fill::Fill);

    // and each view keeps its own
    first.display().shading = v3d::editor::view::Shading::Flat;
    first.display().cull = v3d::editor::view::ViewPort::Cull::None;
    BOOST_CHECK(second.display().shading == v3d::editor::view::Shading::Smooth);
    BOOST_CHECK(second.display().cull == v3d::editor::view::ViewPort::Cull::Back);
}

/**
 * A rendered view shows the figures' parts, so a click finds them there. It shows no weights, since
 * its picture has none.
 **/
BOOST_AUTO_TEST_CASE(a_rendered_view_shows_its_figures) {
    v3d::editor::view::ViewPort view("view", v3d::type::camera::Profile("view"));
    for (const v3d::editor::view::Shading shading : { v3d::editor::view::Shading::Smooth, v3d::editor::view::Shading::Rendered }) {
        view.display().shading = shading;
        view.show(v3d::editor::view::ViewPort::SHOW_FIGURE, true);
        BOOST_CHECK(view.visible().figures);
        view.show(v3d::editor::view::ViewPort::SHOW_FIGURE, false);
        BOOST_CHECK(!view.visible().figures);
    }
    view.show(v3d::editor::view::ViewPort::SHOW_WEIGHTS, true);
    BOOST_CHECK(!view.visible().weights);
}

/**
 * A shading has a name a viewport's state keeps it by, and a name that is neither gives none.
 **/
BOOST_AUTO_TEST_CASE(a_shading_is_named_in_a_state) {
    for (const v3d::editor::view::Shading each : { v3d::editor::view::Shading::Flat, v3d::editor::view::Shading::Smooth, v3d::editor::view::Shading::Rendered }) {
        BOOST_CHECK(v3d::editor::view::shading(v3d::editor::view::name(each)) == each);
    }
    BOOST_CHECK_EQUAL(v3d::editor::view::name(v3d::editor::view::Shading::Smooth), "smooth");
    BOOST_CHECK_EQUAL(v3d::editor::view::name(v3d::editor::view::Shading::Rendered), "rendered");
    BOOST_CHECK(!v3d::editor::view::shading("Smooth"));
    BOOST_CHECK(!v3d::editor::view::shading(""));
}

};  // namespace
