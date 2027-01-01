/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/ViewPort.h>

#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::scene::item::Item;
using v3d::editor::tool::Transform;

/**
 * Selected items in a front view at frame 12, with auto key on, and a tool that drags them. A world
 * unit is two hundred pixels.
 **/
struct Keying final {
    explicit Keying(const std::vector<boost::shared_ptr<Item>>& dragged) :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        transformTool(boost::make_shared<Transform>(scene, boost::shared_ptr<v3d::log::Logger>())) {
        for (const boost::shared_ptr<Item>& item : dragged) {
            item->selected(true);
            scene->add(item);
        }
        scene->timeline({ .frame = 12, .autoKey = true });
        v3d::type::camera::Profile profile("front");
        profile.eye(glm::vec3(0.0F, 0.0F, 1.0F));
        profile.lookat(glm::vec3(0.0F));
        const boost::shared_ptr<v3d::editor::view::ViewPort> view = boost::make_shared<v3d::editor::view::ViewPort>("front", profile);
        view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        transformTool->view(view);
        transformTool->commands(history);
    }

    /**
     * Press at the first of a list of points, move through the others and let go at the last. Each
     * is in pixels from the pivot, with y down.
     **/
    void drag(Transform::Mode mode, const std::vector<glm::vec2>& points) const {
        transformTool->mode(mode);
        const boost::shared_ptr<v3d::type::camera::Camera> camera = transformTool->view()->camera();
        camera->createProjection();
        camera->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        const glm::vec2 pivot(camera->project(transformTool->target().pivot(), viewport));
        transformTool->button(1, true, pivot + points.front());
        BOOST_REQUIRE(transformTool->dragging());
        for (const glm::vec2& point : points) {
            transformTool->motion(pivot + point);
        }
        transformTool->button(1, false, pivot + points.back());
    }

    /** The paths of an item's curves that have a key on frame 12. **/
    std::set<std::string> keyed(const Item& item) const {
        std::set<std::string> found;
        for (const auto& [path, curve] : scene->curves(item.id())) {
            if (curve.keys().back().frame == 12.0F) {
                found.insert(path);
            }
        }
        return found;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<Transform> transformTool;
};

boost::shared_ptr<Item> cube() {
    return boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
}

/**
 * A drag that takes an item along x and back while it moves it up keys y alone. The item is given
 * back the x it held, which is not where a curve shows it.
 **/
BOOST_AUTO_TEST_CASE(rounding_keys_no_axis_test) {
    for (const boost::shared_ptr<Item>& item : { cube(), boost::shared_ptr<Item>(boost::make_shared<v3d::editor::scene::item::flat::Joint>()) }) {
        const Keying keying({ item });
        v3d::animation::Curve curve;
        curve.set(1.0F, 0.37F);
        BOOST_REQUIRE(keying.scene->curve(item->id(), "translation.x", curve));
        keying.scene->frame(12);
        const v3d::editor::command::Stand held = v3d::editor::command::standOf(*item);

        keying.drag(Transform::Mode::Translate, { { 0.0F, 0.0F }, { 13.0F, -30.0F }, { 71.0F, -71.0F }, { 37.0F, -90.0F }, { 0.0F, -100.0F } });
        BOOST_CHECK(keying.keyed(*item) == std::set<std::string>({ "translation.y" }));
        BOOST_CHECK_EQUAL(keying.history->undoDepth(), 1U);
        const v3d::editor::command::Stand now = v3d::editor::command::standOf(*item);
        BOOST_CHECK_EQUAL(now.placement.position.x, held.placement.position.x);
        BOOST_REQUIRE_EQUAL(now.flat.has_value(), held.flat.has_value());
        if (now.flat && held.flat) {
            BOOST_CHECK_EQUAL(now.flat->own.translation.x, held.flat->own.translation.x);
        }
    }
}

/**
 * A turn that comes back to where it began is no change, and the item holds what it did to the
 * last bit. A whole turn of an item whose rotation is a quaternion comes back too.
 **/
BOOST_AUTO_TEST_CASE(rounding_turns_back_test) {
    const glm::vec2 right(90.0F, 0.0F);
    const glm::vec2 up(0.0F, -90.0F);
    const std::vector<glm::vec2> outAndBack{ right, { 83.0F, -35.0F }, { 64.0F, -64.0F }, { 31.0F, -85.0F }, { 70.0F, -57.0F }, right };
    const std::vector<glm::vec2> wholeTurn{ right, up, -right, -up, right };

    const boost::shared_ptr<v3d::editor::scene::item::flat::Joint> joint = boost::make_shared<v3d::editor::scene::item::flat::Joint>();
    const v3d::editor::scene::item::flat::Pose held = joint->pose();
    const Keying flat({ joint });
    flat.drag(Transform::Mode::Rotate, outAndBack);
    BOOST_CHECK_EQUAL(flat.history->undoDepth(), 0U);
    BOOST_CHECK(flat.keyed(*joint).empty());
    BOOST_CHECK(joint->pose() == held);

    for (const std::vector<glm::vec2>& points : { outAndBack, wholeTurn }) {
        const boost::shared_ptr<Item> item = cube();
        const glm::quat rotation = item->rotation();
        const Keying keying({ item });
        keying.drag(Transform::Mode::Rotate, points);
        BOOST_CHECK_EQUAL(keying.history->undoDepth(), 0U);
        BOOST_CHECK(keying.keyed(*item).empty());
        BOOST_CHECK(item->rotation() == rotation);
    }
}

/**
 * A turn of several items does not key the translation of one that stands at the pivot. The pivot
 * is the mean of their places, so the item is off it by rounding.
 **/
BOOST_AUTO_TEST_CASE(rounding_keys_no_place_at_the_pivot_test) {
    for (const float middle : { 0.1F, 0.17F, 0.23F, 0.31F }) {
        const std::vector<boost::shared_ptr<Item>> items{ cube(), cube(), cube() };
        items[0]->translation(glm::vec3(middle - 0.4F, 0.1F, 0.0F));
        items[1]->translation(glm::vec3(middle, 0.1F, 0.0F));
        items[2]->translation(glm::vec3(middle + 0.4F, 0.1F, 0.0F));
        const Keying keying(items);
        keying.drag(Transform::Mode::Rotate, { { 90.0F, 0.0F }, { 64.0F, -64.0F }, { 0.0F, -90.0F } });
        BOOST_CHECK(keying.keyed(*items[1]) == std::set<std::string>({ "rotation.x", "rotation.y", "rotation.z" }));
        BOOST_CHECK(items[1]->translation() == glm::vec3(middle, 0.1F, 0.0F));
        BOOST_CHECK(keying.keyed(*items[0]).contains("translation.y"));
        BOOST_CHECK(keying.keyed(*items[2]).contains("translation.y"));
    }
}

};  // namespace
