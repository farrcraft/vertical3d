/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::scene::Scene;
using v3d::material::Id;
using v3d::material::Material;

std::vector<std::string> names(const Scene& scene) {
    std::vector<std::string> made;
    for (const boost::shared_ptr<const Material>& each : scene.materials()) {
        made.push_back(each->name);
    }
    return made;
}

/**
 * Materials come in the order of their names, are found by id and by name, and are not items.
 **/
BOOST_AUTO_TEST_CASE(scene_holds_materials_test) {
    Scene scene;
    const Material paint = Material::make("Paint");
    const Material gold = Material::make("Gold");
    BOOST_REQUIRE(scene.add(paint));
    BOOST_REQUIRE(scene.add(gold));
    BOOST_CHECK((names(scene) == std::vector<std::string>{ "Gold", "Paint" }));
    BOOST_CHECK_EQUAL(scene.count(), 0U);
    BOOST_REQUIRE(scene.material(gold.id));
    BOOST_CHECK(*scene.material(gold.id) == gold);
    BOOST_CHECK(scene.materialNamed("Paint") == scene.material(paint.id));
    BOOST_CHECK(!scene.material(Id::make()));
    BOOST_CHECK(!scene.materialNamed("Chrome"));

    // one of an id the scene holds is not added again
    BOOST_CHECK(!scene.add(gold));
    BOOST_CHECK_EQUAL(scene.materials().size(), 2U);

    // one with no id is given one
    const boost::shared_ptr<const Material> made = scene.add(Material{ .name = "Chrome" });
    BOOST_REQUIRE(made);
    BOOST_CHECK(!made->id.nil());

    scene.clear();
    BOOST_CHECK(scene.materials().empty());
}

/**
 * An item says which material each slot has. A material is taken off every slot when it leaves the
 * scene, and stays on them when another is put in its place.
 **/
BOOST_AUTO_TEST_CASE(scene_items_wear_materials_test) {
    Scene scene;
    const Material gold = Material::make("Gold");
    const Material paint = Material::make("Paint");
    scene.add(gold);
    scene.add(paint);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene.add(cube);
    BOOST_CHECK(cube->worn(0).nil());
    BOOST_REQUIRE(v3d::brep::addSlot(*cube->geometry(), "body").has_value());
    BOOST_REQUIRE(v3d::brep::addSlot(*cube->geometry(), "trim").has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*cube->geometry(), { 0, 1 }, 0).has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*cube->geometry(), { 2 }, 1).has_value());
    BOOST_CHECK(cube->worn(0).nil());

    const std::uint64_t before = cube->revision();
    cube->materials({ { "body", gold.id }, { "trim", paint.id }, { "none", Id() } });
    BOOST_CHECK_GT(cube->revision(), before);
    BOOST_CHECK_EQUAL(cube->materials().size(), 2U);
    BOOST_CHECK(cube->worn(1) == gold.id);
    BOOST_CHECK(cube->worn(2) == paint.id);
    BOOST_CHECK(cube->worn(3).nil());
    BOOST_CHECK(cube->material("none").nil());

    const std::vector<Scene::Worn> wearing = scene.wearing(gold.id);
    BOOST_REQUIRE_EQUAL(wearing.size(), 1U);
    BOOST_CHECK(wearing[0].mesh == cube);
    BOOST_CHECK_EQUAL(wearing[0].slot, "body");

    BOOST_REQUIRE(scene.replace(gold));
    BOOST_CHECK(cube->worn(0) == gold.id);
    BOOST_REQUIRE(scene.remove(gold.id));
    BOOST_CHECK(cube->worn(0).nil());
    BOOST_CHECK(cube->worn(2) == paint.id);
}

/**
 * No two materials share a name, and an item may have a material's.
 **/
BOOST_AUTO_TEST_CASE(scene_material_names_are_unique_test) {
    Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    cube->name("Gold");
    scene.add(cube);
    const Material gold = Material::make("Gold");
    const Material other = Material::make("Gold");
    BOOST_CHECK_EQUAL(scene.add(gold)->name, "Gold");
    BOOST_CHECK_EQUAL(scene.add(other)->name, "Gold.001");
    BOOST_CHECK_EQUAL(scene.available("Gold.001", Id()), "Gold.002");
    BOOST_CHECK_EQUAL(scene.available("Gold.001", other.id), "Gold.001");
    BOOST_CHECK_EQUAL(scene.available("", Id()), "Material");
}

/**
 * An edit puts another material in the place of the one held, which a pointer kept from before it
 * still shows as it was.
 **/
BOOST_AUTO_TEST_CASE(scene_replaces_a_material_test) {
    Scene scene;
    const Material gold = Material::make("Gold");
    scene.add(gold);
    scene.add(Material::make("Paint"));
    const boost::shared_ptr<const Material> before = scene.material(gold.id);

    Material changed = gold;
    changed.name = "Paint";
    const boost::shared_ptr<const Material> after = scene.replace(changed);
    BOOST_REQUIRE(after);
    BOOST_CHECK_EQUAL(after->name, "Paint.001");
    BOOST_CHECK(after->id == gold.id);
    BOOST_CHECK_EQUAL(before->name, "Gold");
    BOOST_CHECK((names(scene) == std::vector<std::string>{ "Paint", "Paint.001" }));

    // one the scene does not hold is not put in
    BOOST_CHECK(!scene.replace(Material::make("Chrome")));
    BOOST_CHECK_EQUAL(scene.materials().size(), 2U);

    // the material and the id given may be the scene's own
    const Id first = scene.materials()[0]->id;
    BOOST_CHECK(scene.replace(*scene.materials()[0]));
    BOOST_CHECK(scene.material(first));
    BOOST_CHECK(scene.remove(scene.materials()[0]->id));
    BOOST_CHECK((names(scene) == std::vector<std::string>{ "Paint.001" }));
}

/**
 * Each change to the materials moves the scene's revision, and a change refused does not.
 **/
BOOST_AUTO_TEST_CASE(scene_material_revision_test) {
    Scene scene;
    const Material gold = Material::make("Gold");
    Scene::Revision last = scene.revision();
    const auto moved = [&scene, &last]() {
        const bool differs = !(scene.revision() == last);
        last = scene.revision();
        return differs;
    };
    scene.add(gold);
    BOOST_CHECK(moved());
    scene.replace(gold);
    BOOST_CHECK(moved());
    scene.add(gold);
    BOOST_CHECK(!moved());
    BOOST_CHECK(scene.remove(gold.id));
    BOOST_CHECK(moved());
    BOOST_CHECK(!scene.remove(gold.id));
    BOOST_CHECK(!moved());
}

};  // namespace
