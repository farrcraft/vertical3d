/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/tests/support/CutOut.h>

#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::scene::figure::Rendered;
using v3d::editor::test::CutOut;

/**
 * A figure with a body on its root, and a hand on a joint beneath a joint.
 **/
struct Held : CutOut {
    Held() :
        CutOut("rendered"),
        arm(joint("arm", root)),
        wrist(joint("wrist", arm)) {
        slot("body", *root, "body.png", { .size = glm::vec2(1.0F) });
        slot("hand", *wrist, "hand.png", { .size = glm::vec2(1.0F) });
    }

    /**
     * The names of the slots whose parts a render has.
     **/
    std::vector<std::string> slots() {
        std::vector<std::string> names;
        for (const boost::shared_ptr<const v3d::editor::scene::figure::Surface>& surface : rendered.of(scene, scene.evaluate())) {
            names.push_back(surface->slot);
        }
        return names;
    }

    boost::shared_ptr<flat::Joint> arm;
    boost::shared_ptr<flat::Joint> wrist;
    Rendered rendered;
};

BOOST_AUTO_TEST_SUITE(figure_rendered_test)

/**
 * A joint renders do not show takes the parts beneath it with it. What the views do not show is
 * still rendered.
 **/
BOOST_FIXTURE_TEST_CASE(a_hidden_joint_hides_the_parts_beneath_it, Held) {
    const std::vector<std::string> all{ "body", "hand" };
    BOOST_TEST(slots() == all, boost::test_tools::per_element());
    figure->shown({ .views = false });
    BOOST_TEST(slots() == all, boost::test_tools::per_element());
    arm->shown({ .renders = false });
    BOOST_TEST(slots() == std::vector<std::string>{ "body" }, boost::test_tools::per_element());
    figure->shown({ .renders = false });
    BOOST_CHECK(slots().empty());
    BOOST_CHECK(rendered.faults().empty());
}

/**
 * A figure is numbered by its place among the figures of the scene, those that are hidden counted.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_is_numbered_by_its_place, Held) {
    const boost::shared_ptr<flat::Figure> first = boost::make_shared<flat::Figure>();
    first->name("First");
    scene.add(first, 0);
    first->shown({ .renders = false });
    slots();
    BOOST_CHECK_EQUAL(rendered.number(figure->documentId()), 2);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
