/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/control/rig/Pane.h>
#include <vertical3d/tests/support/Limb.h>

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * A sleeve bound to a posed arm, and a joint called stand that is no part of it. The sleeve is
 * selected.
 **/
struct Bench : v3d::editor::test::Pane {
    Bench() :
        Pane("v3d_skin_rows"),
        limb(document->scene()) {
        limb.joint("stand", glm::vec3(0.0F, 4.0F, 0.0F), nullptr);
        look = [this]() {
            std::ostringstream made;
            for (const auto& deformer : limb.sleeve->deformers().deformers()) {
                made << deformer.name << " " << v3d::editor::scene::deform::name(deformer.skinning.method);
                for (const auto& bind : deformer.skinning.binds) {
                    made << " " << bind.group << " " << bind.joint << " " << bind.matrix[3].x << " " << bind.matrix[3].y;
                }
            }
            const auto* const weights =
                limb.sleeve->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
            if (weights != nullptr) {
                for (const v3d::brep::weight::Influences& point : *weights) {
                    for (const v3d::brep::weight::Influence& each : point) {
                        made << " " << each.group << ":" << each.weight;
                    }
                }
            }
            return made.str();
        };
        select("Sleeve");
    }

    /** The document id of the joint a group follows, or 0. **/
    std::int64_t follows(const std::string& group) const {
        const auto& binds = limb.sleeve->deformers().deformers().front().skinning.binds;
        const auto found = std::ranges::find(binds, group, &v3d::editor::scene::deform::Skinning::Bind::group);
        return found == binds.end() ? 0 : found->joint;
    }

    v3d::editor::test::Limb limb;
};

BOOST_AUTO_TEST_SUITE(skin_rows_test)

/**
 * A skin's row lists each group with the joint it follows, and another joint or none is chosen for
 * it as one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_follows_another_joint, Bench) {
    BOOST_CHECK(wrote("wrist.L"));
    one("map skin group", [this]() { pick(at("elbow.L", "Groups"), "spine"); });
    BOOST_CHECK_EQUAL(follows("elbow.L"), limb.spine->documentId());
    one("map skin group", [this]() { pick(at("elbow.L", "Groups"), "None"); });
    BOOST_CHECK_EQUAL(follows("elbow.L"), 0);
    BOOST_CHECK_EQUAL(follows("wrist.L"), limb.wrist->documentId());
    click(at("Groups", "Make Weights"));
    BOOST_CHECK(!wrote("wrist.L"));
    click(at("Groups", "Make Weights"));
    BOOST_CHECK(wrote("wrist.L"));
}

/**
 * How the joints are blended is chosen from a list.
 **/
BOOST_FIXTURE_TEST_CASE(a_method_is_chosen, Bench) {
    one("set skin method", [this]() { pick(at("Method", "Skin"), "Dual Quaternion"); });
    BOOST_CHECK(limb.sleeve->deformers().deformers().front().skinning.method == v3d::editor::scene::deform::Skinning::Method::DualQuaternion);
}

/**
 * The buttons bind the skin again where its joints stand, unbind it, and make its weights. A skin
 * that follows no joint has none of them, and is bound to a skeleton from its topmost joint.
 **/
BOOST_FIXTURE_TEST_CASE(a_skin_is_bound_and_unbound, Bench) {
    one("bind skin", [this]() { click(at("Bind Again", "Skin")); });
    one("unbind skin", [this]() { click(at("Unbind", "Skin")); });
    BOOST_CHECK(!wrote("Unbind"));
    BOOST_CHECK(wrote("The skin follows no joint"));
    one("bind skin", [this]() { pick(at("Bind to", "Skin"), "spine"); });
    BOOST_CHECK_EQUAL(follows("spine"), limb.spine->documentId());
    BOOST_CHECK_EQUAL(follows("wrist.L"), limb.wrist->documentId());
    BOOST_CHECK_EQUAL(follows("stand"), 0);
}

/**
 * Weights are made for every point, and for the selected ones alone when any is. A group the brush
 * has locked keeps its weights.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_made, Bench) {
    const boost::shared_ptr<v3d::editor::tool::WeightBrush> brush = boost::make_shared<v3d::editor::tool::WeightBrush>(
        v3d::editor::tool::WeightBrush::Parts{ .scene = document->scene(), .commands = document->history(),
            .shown = boost::make_shared<v3d::editor::view::weight::Shown>(), .refuse = [](const std::string& /*reason*/) {} });
    editor.weights(boost::make_shared<v3d::editor::view::weight::Shown>(), brush);
    const auto wholly = [this]() {
        // every point in the first group alone, which no way of making weights gives
        auto* const weights = limb.sleeve->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        BOOST_REQUIRE(weights != nullptr);
        for (v3d::brep::weight::Influences& each : *weights) {
            each = { { .group = 0, .weight = 1.0F } };
        }
        limb.sleeve->geometry()->touch();
        frame({});
    };
    const auto changed = [this]() {
        const auto& weights = *limb.sleeve->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        return std::ranges::count_if(weights, [](const auto& each) { return each.size() != 1 || each.front().group != 0; });
    };
    wholly();
    one("weigh by joints", [this]() { click(at("Make Weights", "Skin")); });
    BOOST_CHECK_GT(changed(), 1);

    wholly();
    v3d::brep::Index far = 0;
    for (v3d::brep::Index point = 0; point < limb.sleeve->geometry()->vertexCount(); point++) {
        far = limb.sleeve->geometry()->vertex(point)->point().x > limb.sleeve->geometry()->vertex(far)->point().x ? point : far;
    }
    document->scene()->components().select(limb.sleeve->id(), v3d::editor::scene::item::Component::Vertex, far, true);
    one("weigh by joints", [this]() { click(at("Make Weights", "Skin")); });
    BOOST_CHECK_EQUAL(changed(), 1);

    wholly();
    auto painting = brush->painting();
    painting.locked = { "shoulder.L", "gone" };
    brush->painting(painting);
    click(at("Make Weights", "Skin"));
    BOOST_CHECK_EQUAL(changed(), 0);
}

/**
 * A mesh with no skin is bound to a skeleton from the list of what can be added, and one that has
 * a skin is not offered it.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_bound, Bench) {
    const auto offered = [this]() {
        const auto add = std::ranges::find(written, "Add", &Written::text);
        BOOST_REQUIRE(add != written.end());
        return std::any_of(add, written.end(), [](const Written& each) { return each.text.starts_with("Skin"); });
    };
    BOOST_CHECK(!offered());
    BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    select("Cube");
    BOOST_CHECK(offered() && !wrote("Bind to"));
    pick(at("Skin", "Add"), "spine");
    const auto cube = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(document->scene()->named("Cube"));
    BOOST_REQUIRE_EQUAL(cube->deformers().deformers().size(), 1U);
    BOOST_CHECK_EQUAL(cube->deformers().deformers().front().skinning.binds.size(), 4U);
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "bind skin");
    BOOST_CHECK(cube->deformers().empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
