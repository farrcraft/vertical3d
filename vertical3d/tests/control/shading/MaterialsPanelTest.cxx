/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <vertical3d/src/control/shading/MaterialsPanel.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>
#include <vertical3d/tests/support/ShadingBench.h>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::control::shading::MaterialsPanel;

/**
 * A materials panel on a bench.
 **/
struct Materials : v3d::editor::test::ShadingBench {
    Materials() :
        materials(document, chosen, [this](const v3d::editor::document::Outcome& outcome) { reported.push_back(outcome); }) {
        panel = [this]() { materials.draw(&layer, 1, region()); };
        frame({});
    }

    MaterialsPanel materials;
};

BOOST_AUTO_TEST_SUITE(materials_panel_test)

/**
 * New makes a material and chooses it, Duplicate copies the chosen one and chooses the copy, and
 * Delete deletes the chosen one. Each is one change in the history, and undo takes it back.
 **/
BOOST_FIXTURE_TEST_CASE(its_buttons_make_copy_and_delete, Materials) {
    const v3d::editor::scene::Scene& scene = *document->scene();
    // with none chosen there is nothing to copy or delete
    BOOST_REQUIRE(click("Duplicate"));
    BOOST_REQUIRE(click("Delete"));
    BOOST_CHECK(reported.empty());

    BOOST_REQUIRE(click("New"));
    BOOST_REQUIRE_EQUAL(scene.materials().size(), 1U);
    const v3d::material::Id made = scene.materials().front()->id;
    BOOST_CHECK(chosen->id() == made);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    BOOST_REQUIRE(click("Duplicate"));
    BOOST_REQUIRE_EQUAL(scene.materials().size(), 2U);
    BOOST_CHECK(chosen->id() != made);
    BOOST_CHECK(scene.material(chosen->id()));

    BOOST_REQUIRE(click("Delete"));
    BOOST_REQUIRE_EQUAL(scene.materials().size(), 1U);
    BOOST_CHECK(scene.materials().front()->id == made);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 3U);
    document->history()->undo();
    BOOST_CHECK_EQUAL(scene.materials().size(), 2U);
    for (const v3d::editor::document::Outcome& outcome : reported) {
        BOOST_CHECK(outcome.has_value());
    }
}

/**
 * The name field renames the chosen material when its typing ends, as one change. A row chooses
 * its material, and a name typed that is already the material's changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(its_field_renames_the_chosen_material, Materials) {
    const v3d::material::Material gold = v3d::material::Material::make("Gold");
    document->scene()->add(gold);
    frame({});
    BOOST_CHECK(!at("Name"));
    BOOST_REQUIRE(click("Gold"));
    BOOST_CHECK(chosen->id() == gold.id);

    // the field's label, and past it the name the caret goes in
    BOOST_REQUIRE(click("Name", 60.0F));
    BOOST_REQUIRE(layer.typing());
    type("Brass");
    BOOST_CHECK_EQUAL(document->scene()->material(gold.id)->name, "Brass");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    BOOST_REQUIRE(click("Name", 60.0F));
    type("Brass");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    BOOST_REQUIRE(click("No Material"));
    BOOST_CHECK(chosen->id().nil());
}

/**
 * The chosen material is assigned to the selected items on every face, or to their selected faces,
 * and no material takes it off. With nothing selected neither button does anything.
 **/
BOOST_FIXTURE_TEST_CASE(it_assigns_to_items_and_to_faces, Materials) {
    BOOST_REQUIRE(click("New"));
    const v3d::material::Id made = chosen->id();
    BOOST_REQUIRE(click("Assign to Items"));
    BOOST_REQUIRE(click("Assign to Faces"));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    cube->selected(true);
    document->scene()->components().select(cube->id(), v3d::editor::scene::item::Component::Face, 2, true);
    BOOST_REQUIRE(click("Assign to Faces"));
    for (v3d::brep::Index face = 0; face < cube->geometry()->faceCount(); face++) {
        BOOST_CHECK(cube->worn(face) == (face == 2 ? made : v3d::material::Id()));
    }

    BOOST_REQUIRE(click("Assign to Items"));
    BOOST_CHECK(cube->worn(0) == made);
    BOOST_REQUIRE(click("No Material"));
    BOOST_REQUIRE(click("Assign to Items"));
    BOOST_CHECK(cube->worn(0).nil());
    BOOST_CHECK(cube->worn(2).nil());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 4U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
