/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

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
