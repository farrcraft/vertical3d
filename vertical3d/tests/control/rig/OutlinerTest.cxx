/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Limb.h>

#include <algorithm>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::control::Outliner;
using v3d::editor::scene::Scene;
using Written = v3d::ui::typeset::Written;
using Names = std::vector<std::string>;

/**
 * An outliner of an arm, its sleeve and a joint called stand, ten pixels a character.
 **/
struct Bench {
    Bench() :
        scene(boost::make_shared<Scene>()),
        limb(scene),
        layer(v3d::ui::typeset::mono(&written)) {
        limb.joint("stand", glm::vec3(0.0F, 4.0F, 0.0F), nullptr);
        canvas.resize(glm::uvec2(600, 600));
        outliner.icons([](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); });
        frame({}, false);
    }

    void frame(const v3d::ui::Immediate::Input& input, bool adding) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        outliner.draw(&layer, scene.get(), 1, glm::vec4(0.0F, 0.0F, 300.0F, 500.0F), adding);
        layer.end();
    }

    /**
     * Click on a row's name, or on the icon that stands before it.
     **/
    void click(const std::string& name, bool icon, bool adding = false) {
        const auto found = std::ranges::find(written, name, &Written::text);
        BOOST_REQUIRE_MESSAGE(found != written.end(), name);
        v3d::ui::Immediate::Input input;
        input.cursor = found->pen + glm::vec2(icon ? -layer.dressing().lineHeight * 0.5F : 5.0F, -4.0F);
        frame(input, adding);
        input.down = true;
        input.pressed = true;
        frame(input, adding);
        input.down = false;
        input.pressed = false;
        input.released = true;
        frame(input, adding);
        frame({}, false);
    }

    Names selected() const {
        Names names;
        for (const auto& each : scene->selection()) {
            names.push_back(each->name());
        }
        std::ranges::sort(names);
        return names;
    }

    boost::shared_ptr<Scene> scene;
    v3d::editor::test::Limb limb;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    v3d::ui::Immediate layer;
    Outliner outliner;
};

BOOST_AUTO_TEST_SUITE(outliner_joint_test)

/**
 * A click on a joint's icon selects it and every joint beneath it, and one on its name selects it
 * alone.
 **/
BOOST_FIXTURE_TEST_CASE(an_icon_selects_a_skeleton, Bench) {
    click("spine", true);
    BOOST_TEST((selected() == Names{ "elbow.L", "shoulder.L", "spine", "wrist.L" }), boost::test_tools::per_element());
    click("elbow.L", true);
    BOOST_TEST((selected() == Names{ "elbow.L", "wrist.L" }), boost::test_tools::per_element());
    click("spine", false);
    BOOST_TEST((selected() == Names{ "spine" }), boost::test_tools::per_element());
}

/**
 * While adding, the joints join what is selected, and leave it when all of them are in it. The icon
 * of an item that is not a joint selects the item.
 **/
BOOST_FIXTURE_TEST_CASE(an_icon_adds_a_skeleton, Bench) {
    click("stand", false);
    click("elbow.L", true, true);
    BOOST_TEST((selected() == Names{ "elbow.L", "stand", "wrist.L" }), boost::test_tools::per_element());
    click("elbow.L", true, true);
    BOOST_TEST((selected() == Names{ "stand" }), boost::test_tools::per_element());
    click("Sleeve", true);
    BOOST_TEST((selected() == Names{ "Sleeve" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
