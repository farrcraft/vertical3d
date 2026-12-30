/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Vertex.h>
#include <api/animation/Curve.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/scene/Visitor.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * Records what it was handed, in the order it was handed it, and through which visit().
 **/
class CountingVisitor final : public v3d::editor::scene::Visitor {
 public:
    void visit(const boost::shared_ptr<v3d::editor::scene::item::Mesh>& mesh, const v3d::editor::scene::evaluation::Placed& /*placed*/,
        const v3d::editor::scene::evaluation::Shape& /*shape*/) override {
        visited.push_back(mesh->id());
        kinds += "m";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::Camera>& camera, const v3d::editor::scene::evaluation::Placed& /*placed*/,
        const v3d::editor::scene::item::Camera::Lens& /*lens*/) override {
        visited.push_back(camera->id());
        kinds += "c";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::Light>& light, const v3d::editor::scene::evaluation::Placed& /*placed*/,
        const v3d::editor::scene::item::Light::Emission& /*emission*/) override {
        visited.push_back(light->id());
        kinds += "l";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::Group>& group, const v3d::editor::scene::evaluation::Placed& /*placed*/) override {
        visited.push_back(group->id());
        kinds += "g";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::Curve>& curve, const v3d::editor::scene::evaluation::Placed& /*placed*/) override {
        visited.push_back(curve->id());
        kinds += "u";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::Bone>& joint, const v3d::editor::scene::evaluation::Placed& /*placed*/) override {
        visited.push_back(joint->id());
        kinds += "j";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::flat::Figure>& figure, const v3d::editor::scene::evaluation::Placed& /*placed*/) override {
        visited.push_back(figure->id());
        kinds += "f";
    }

    void visit(const boost::shared_ptr<v3d::editor::scene::item::lattice::Lattice>& lattice, const v3d::editor::scene::evaluation::Placed& /*placed*/,
        const v3d::editor::scene::item::lattice::Cage& /*cage*/) override {
        visited.push_back(lattice->id());
        kinds += "t";
    }

    void leave(const boost::shared_ptr<v3d::editor::scene::item::Item>& item) override {
        left.push_back(item->id());
    }

    std::vector<unsigned int> visited;
    std::vector<unsigned int> left;
    std::string kinds;
};

boost::shared_ptr<v3d::editor::scene::item::Mesh> emptyMesh() {
    return boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>());
}

/**
 * A curve of two keys, with the values given at frames 1 and 11.
 **/
v3d::animation::Curve between(float first, float second) {
    v3d::animation::Curve curve;
    curve.set(1.0F, first);
    curve.set(11.0F, second);
    return curve;
}

/**
 * Where an evaluation puts an item, in its parent's space.
 **/
glm::vec3 position(const v3d::editor::scene::evaluation::Evaluation& evaluation, const v3d::editor::scene::item::Item& item) {
    return evaluation.pose(item).placement.position;
}

BOOST_AUTO_TEST_CASE(scene_empty_test) {
    v3d::editor::scene::Scene scene;

    BOOST_CHECK_EQUAL(scene.count(), 0U);
    BOOST_CHECK_EQUAL(static_cast<bool>(scene.mesh(1)), false);
    BOOST_CHECK_EQUAL(static_cast<bool>(scene.item(1)), false);
    BOOST_CHECK_EQUAL(scene.remove(1), false);

    CountingVisitor visitor;
    scene.accept(&visitor);
    BOOST_CHECK_EQUAL(visitor.visited.size(), 0U);

    // an empty scene is an unopened document, not an error
    scene.accept(nullptr);
}

/**
 * An item is shown where it and every item above it are. A walk of the views or of renders
 * leaves out an item that is not shown there, with everything beneath it, and a walk of every
 * item leaves out nothing.
 **/
BOOST_AUTO_TEST_CASE(scene_shown_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> holder = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> held = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> beside = emptyMesh();
    scene.add(holder);
    scene.add(held);
    scene.add(beside);
    scene.parent(held->id(), holder->id());
    BOOST_CHECK(held->shown() == v3d::editor::scene::item::Item::Shown{});
    BOOST_CHECK(!scene.shown(emptyMesh()->id()).views);

    holder->shown({ .views = false, .renders = true });
    beside->shown({ .views = true, .renders = false });
    BOOST_CHECK(scene.shown(held->id()) == (v3d::editor::scene::item::Item::Shown{ .views = false, .renders = true }));
    BOOST_CHECK(held->shown() == v3d::editor::scene::item::Item::Shown{});
    BOOST_CHECK(scene.shown(beside->id()) == (v3d::editor::scene::item::Item::Shown{ .views = true, .renders = false }));

    CountingVisitor views;
    scene.accept(&views, v3d::editor::scene::Scene::Showing::Views);
    BOOST_CHECK(views.visited == std::vector<unsigned int>{ beside->id() });
    BOOST_CHECK(views.left == std::vector<unsigned int>{ beside->id() });
    CountingVisitor renders;
    scene.accept(&renders, v3d::editor::scene::Scene::Showing::Renders);
    BOOST_CHECK((renders.visited == std::vector<unsigned int>{ holder->id(), held->id() }));
    CountingVisitor every;
    scene.accept(&every);
    BOOST_CHECK_EQUAL(every.visited.size(), 3U);
}

/**
 * A walk of the views or of renders leaves out a joint that a skin the figure does not wear owns,
 * with everything beneath it, and a walk of every item leaves out nothing.
 **/
BOOST_AUTO_TEST_CASE(scene_walks_the_skin_worn_test) {
    using Showing = v3d::editor::scene::Scene::Showing;
    const v3d::editor::test::Puppet puppet;
    v3d::editor::scene::Scene& scene = *puppet.scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> held = emptyMesh();
    scene.add(held);
    BOOST_REQUIRE(scene.parent(held->id(), puppet.arm->id()));
    v3d::editor::scene::item::flat::Setup setup = puppet.figure->setup();
    const std::int64_t red = scene.nextDocumentId();
    scene.nextDocumentId(red + 1);
    setup.skins.push_back({ .id = red, .name = "red", .joints = { puppet.arm->documentId() } });
    BOOST_REQUIRE(scene.setup(puppet.figure->id(), setup).has_value());
    const auto walked = [&scene, &puppet, &held](Showing showing) {
        CountingVisitor visitor;
        scene.accept(&visitor, showing);
        const std::vector<unsigned int>& ids = visitor.visited;
        BOOST_CHECK(std::ranges::find(ids, puppet.body->id()) != ids.end());
        const bool arm = std::ranges::find(ids, puppet.arm->id()) != ids.end();
        BOOST_CHECK_EQUAL(std::ranges::find(ids, held->id()) != ids.end(), arm);
        return arm;
    };
    BOOST_CHECK(!walked(Showing::Views));
    BOOST_CHECK(!walked(Showing::Renders));
    BOOST_CHECK(walked(Showing::Every));
    BOOST_CHECK(!scene.shown(held->id()).views);
    setup.worn = red;
    BOOST_REQUIRE(scene.setup(puppet.figure->id(), setup).has_value());
    BOOST_CHECK(walked(Showing::Views));
    BOOST_CHECK(walked(Showing::Renders));
}

BOOST_AUTO_TEST_CASE(scene_add_test) {
    v3d::editor::scene::Scene scene;

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = emptyMesh();

    const unsigned int firstID = scene.add(first);
    const unsigned int secondID = scene.add(second);

    BOOST_CHECK_EQUAL(scene.count(), 2U);
    BOOST_CHECK_EQUAL(firstID, first->id());
    BOOST_CHECK(firstID != secondID);

    // an item is found by the id its node base carries, not by where it sits
    BOOST_CHECK_EQUAL(scene.mesh(secondID).get(), second.get());
    BOOST_CHECK_EQUAL(scene.remove(firstID), true);
    BOOST_CHECK_EQUAL(scene.count(), 1U);
    BOOST_CHECK_EQUAL(scene.mesh(secondID).get(), second.get());
    BOOST_CHECK_EQUAL(static_cast<bool>(scene.mesh(firstID)), false);

    // an empty pointer is not an item, and adding one leaves the scene alone
    BOOST_CHECK_EQUAL(scene.add(boost::shared_ptr<v3d::editor::scene::item::Item>()), 0U);
    BOOST_CHECK_EQUAL(scene.count(), 1U);

    scene.clear();
    BOOST_CHECK_EQUAL(scene.count(), 0U);
}

BOOST_AUTO_TEST_CASE(scene_names_test) {
    v3d::editor::scene::Scene scene;
    const auto named = [&scene](const std::string& name) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
        mesh->name(name);
        scene.add(mesh);
        return mesh;
    };

    // a free name is kept, and a taken one takes the lowest free number after it
    BOOST_CHECK_EQUAL(named("Cube")->name(), "Cube");
    BOOST_CHECK_EQUAL(named("Cube")->name(), "Cube.001");
    BOOST_CHECK_EQUAL(named("Cube")->name(), "Cube.002");
    // a number already on a taken name is replaced, not added to
    BOOST_CHECK_EQUAL(named("Cube.001")->name(), "Cube.003");
    // a dot that ends no number of three digits is part of the name
    BOOST_CHECK_EQUAL(named("v1.2")->name(), "v1.2");
    BOOST_CHECK_EQUAL(named("v1.2")->name(), "v1.2.001");
    // an item with no name is called by its kind
    BOOST_CHECK_EQUAL(named("")->name(), "Mesh");
    BOOST_CHECK_EQUAL(named("")->name(), "Mesh.001");

    // a removed item's name is free again, and the lowest free number is taken
    BOOST_REQUIRE(scene.named("Cube.001"));
    BOOST_CHECK_EQUAL(scene.remove(scene.named("Cube.001")->id()), true);
    BOOST_CHECK_EQUAL(static_cast<bool>(scene.named("Cube.001")), false);
    BOOST_CHECK_EQUAL(named("Cube")->name(), "Cube.001");

    // an item's own name is not taken from it
    const boost::shared_ptr<v3d::editor::scene::item::Item> cube = scene.named("Cube");
    BOOST_REQUIRE(cube);
    BOOST_CHECK_EQUAL(scene.available("Cube", *cube), "Cube");
    BOOST_CHECK_EQUAL(scene.available("Cube.002", *cube), "Cube.004");
}

BOOST_AUTO_TEST_CASE(scene_kinds_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(camera);
    scene.add(mesh);
    scene.add(light);

    // every kind is held in the one list, and found by its id
    BOOST_CHECK_EQUAL(scene.count(), 3U);
    BOOST_CHECK(scene.item(camera->id()) == camera);
    BOOST_CHECK(scene.item(light->id()) == light);

    // the typed lookup finds only a mesh
    BOOST_CHECK(scene.mesh(mesh->id()) == mesh);
    BOOST_CHECK(!scene.mesh(camera->id()));

    BOOST_CHECK_EQUAL(scene.remove(camera->id()), true);
    BOOST_CHECK(!scene.item(camera->id()));
    BOOST_CHECK_EQUAL(scene.count(), 2U);
}

BOOST_AUTO_TEST_CASE(scene_document_ids_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> second = boost::make_shared<v3d::editor::scene::item::Camera>();
    BOOST_CHECK_EQUAL(first->documentId(), 0);

    // the scene gives each item the next document id as it is first added
    scene.add(first);
    scene.add(second);
    BOOST_CHECK_EQUAL(first->documentId(), 1);
    BOOST_CHECK_EQUAL(second->documentId(), 2);
    BOOST_CHECK_EQUAL(scene.nextDocumentId(), 3);

    // an item taken out and put back, as an undone creation is redone, keeps its id, and the
    // id is not given to anything else meanwhile
    scene.remove(first->id());
    const boost::shared_ptr<v3d::editor::scene::item::Light> third = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(third);
    scene.add(first);
    BOOST_CHECK_EQUAL(first->documentId(), 1);
    BOOST_CHECK_EQUAL(third->documentId(), 3);

    // a closed document starts its ids again
    scene.clear();
    BOOST_CHECK_EQUAL(scene.nextDocumentId(), 1);
}

BOOST_AUTO_TEST_CASE(scene_visit_order_test) {
    v3d::editor::scene::Scene scene;

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = emptyMesh();
    scene.add(first);
    scene.add(light);
    scene.add(camera);
    scene.add(second);

    CountingVisitor visitor;
    scene.accept(&visitor);

    // insertion order across the kinds, each through the visit() for its own kind
    BOOST_REQUIRE_EQUAL(visitor.visited.size(), 4U);
    BOOST_CHECK_EQUAL(visitor.visited[0], first->id());
    BOOST_CHECK_EQUAL(visitor.visited[1], light->id());
    BOOST_CHECK_EQUAL(visitor.visited[2], camera->id());
    BOOST_CHECK_EQUAL(visitor.visited[3], second->id());
    BOOST_CHECK_EQUAL(visitor.kinds, "mlcm");
}

BOOST_AUTO_TEST_CASE(scene_deselect_test) {
    v3d::editor::scene::Scene scene;

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    std::vector<glm::vec3> quad;
    quad.push_back(glm::vec3(0.0F, 0.0F, 0.0F));
    quad.push_back(glm::vec3(1.0F, 0.0F, 0.0F));
    quad.push_back(glm::vec3(1.0F, 1.0F, 0.0F));
    quad.push_back(glm::vec3(0.0F, 1.0F, 0.0F));
    mesh->geometry()->restore(v3d::brep::build::mesh(v3d::brep::build::Polygons::of({ quad }), v3d::brep::build::Options{}).value().mesh->snapshot());
    mesh->selected(true);
    scene.components().select(mesh->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    scene.add(mesh);
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    light->selected(true);
    scene.add(light);

    scene.deselectComponents();

    // a component deselect leaves the objects selected
    BOOST_CHECK_EQUAL(scene.components().selected(mesh->id(), v3d::editor::scene::item::Component::Edge, 0), false);
    BOOST_CHECK_EQUAL(mesh->selected(), true);

    scene.components().select(mesh->id(), v3d::editor::scene::item::Component::Edge, 0, true);
    scene.deselect();

    // a scene wide deselect clears the items of every kind, and the components too
    BOOST_CHECK_EQUAL(mesh->selected(), false);
    BOOST_CHECK_EQUAL(light->selected(), false);
    BOOST_CHECK_EQUAL(scene.components().selected(mesh->id(), v3d::editor::scene::item::Component::Edge, 0), false);
}

BOOST_AUTO_TEST_CASE(scene_selection_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> third = emptyMesh();
    scene.add(first);
    scene.add(camera);
    scene.add(second);
    scene.add(third);
    BOOST_CHECK(scene.selection().empty());

    // the set comes back in insertion order, whatever order the flags were set in
    third->selected(true);
    camera->selected(true);
    first->selected(true);
    const v3d::editor::scene::Items selection = scene.selection();
    BOOST_REQUIRE_EQUAL(selection.size(), 3U);
    BOOST_CHECK(selection[0] == first);
    BOOST_CHECK(selection[1] == camera);
    BOOST_CHECK(selection[2] == third);

    // and of one kind, the selected items of that kind only
    const v3d::editor::scene::Meshes meshes = scene.selected<v3d::editor::scene::item::Mesh>();
    BOOST_REQUIRE_EQUAL(meshes.size(), 2U);
    BOOST_CHECK(meshes[0] == first);
    BOOST_CHECK(meshes[1] == third);
    BOOST_CHECK_EQUAL(scene.selected<v3d::editor::scene::item::Camera>().size(), 1U);
    BOOST_CHECK(scene.selected<v3d::editor::scene::item::Light>().empty());
}

BOOST_AUTO_TEST_CASE(scene_parent_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(mesh);
    scene.add(group);
    scene.add(light);

    // nothing has a parent until one is given
    BOOST_CHECK(!scene.parent(mesh->id()));
    BOOST_CHECK_EQUAL(scene.children(0).size(), 3U);

    BOOST_CHECK(scene.parent(mesh->id(), group->id()));
    BOOST_CHECK(scene.parent(group->id(), light->id()));
    BOOST_CHECK(scene.parent(mesh->id()) == group);
    const v3d::editor::scene::Items above = scene.ancestors(mesh->id());
    BOOST_REQUIRE_EQUAL(above.size(), 2U);
    BOOST_CHECK(above[0] == group);
    BOOST_CHECK(above[1] == light);
    BOOST_CHECK(scene.ancestors(light->id()).empty());

    // the items with no parent, and the items beneath one, come in the scene's order
    const v3d::editor::scene::Items roots = scene.children(0);
    BOOST_REQUIRE_EQUAL(roots.size(), 1U);
    BOOST_CHECK(roots[0] == light);
    BOOST_REQUIRE_EQUAL(scene.children(group->id()).size(), 1U);
    BOOST_CHECK(scene.children(group->id())[0] == mesh);

    // an item cannot be its own parent, nor go beneath anything beneath it, and a link to an
    // item the scene does not hold is refused. Each refusal leaves the hierarchy as it was
    BOOST_CHECK(!scene.parent(group->id(), group->id()));
    BOOST_CHECK(!scene.parent(light->id(), mesh->id()));
    BOOST_CHECK(!scene.parent(mesh->id(), boost::make_shared<v3d::editor::scene::item::Group>()->id()));
    BOOST_CHECK(!scene.parent(boost::make_shared<v3d::editor::scene::item::Group>()->id(), group->id()));
    BOOST_CHECK(scene.parent(group->id()) == light);
    BOOST_CHECK(!scene.parent(light->id()));

    // a parent of 0 leaves the item with none
    BOOST_CHECK(scene.parent(group->id(), 0));
    BOOST_CHECK(!scene.parent(group->id()));
    BOOST_CHECK_EQUAL(scene.children(0).size(), 2U);

    // a closed document has no hierarchy left
    scene.clear();
    scene.add(mesh);
    scene.add(group);
    BOOST_CHECK(!scene.parent(mesh->id()));
}

BOOST_AUTO_TEST_CASE(scene_remove_beneath_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> top = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Group> middle = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> bottom = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> apart = emptyMesh();
    scene.add(bottom);
    scene.add(top);
    scene.add(apart);
    scene.add(middle);
    scene.parent(middle->id(), top->id());
    scene.parent(bottom->id(), middle->id());

    // removing an item takes everything beneath it, at every depth, and nothing else
    BOOST_CHECK(scene.remove(top->id()));
    BOOST_CHECK_EQUAL(scene.count(), 1U);
    BOOST_CHECK(scene.item(apart->id()) == apart);

    // the links among them go too, so the items come back with no parent
    scene.add(top);
    scene.add(middle);
    BOOST_CHECK(!scene.parent(middle->id()));
    BOOST_CHECK(scene.children(top->id()).empty());

    // removing a child leaves its parent where it is
    scene.parent(middle->id(), top->id());
    BOOST_CHECK(scene.remove(middle->id()));
    BOOST_CHECK(scene.item(top->id()) == top);
    BOOST_CHECK(scene.children(top->id()).empty());
}

BOOST_AUTO_TEST_CASE(scene_visit_beneath_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> child = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> loose = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(child);
    scene.add(loose);
    scene.add(group);
    scene.add(light);
    scene.parent(child->id(), group->id());
    scene.parent(light->id(), group->id());

    CountingVisitor visitor;
    scene.accept(&visitor);

    // each parent before its children, though the children came first in the scene, and
    // children in the scene's order
    const std::vector<unsigned int> visited{ loose->id(), group->id(), child->id(), light->id() };
    BOOST_CHECK(visitor.visited == visited);
    BOOST_CHECK_EQUAL(visitor.kinds, "mgml");

    // an item is left once everything beneath it has been
    const std::vector<unsigned int> left{ loose->id(), child->id(), light->id(), group->id() };
    BOOST_CHECK(visitor.left == left);
}

BOOST_AUTO_TEST_CASE(scene_curves_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(mesh);
    scene.add(light);

    // a curve is set on a property the item's kind declares, and refused on any other or on
    // an item the scene does not hold
    BOOST_CHECK(scene.curve(mesh->id(), "translation.x", between(0.0F, 10.0F)));
    BOOST_CHECK(!scene.curve(mesh->id(), "emission.intensity", between(0.0F, 1.0F)));
    BOOST_CHECK(!scene.curve(emptyMesh()->id(), "translation.x", between(0.0F, 1.0F)));
    BOOST_CHECK(scene.curve(light->id(), "emission.intensity", between(1.0F, 3.0F)));
    BOOST_CHECK_EQUAL(scene.curves(mesh->id()).size(), 1U);
    BOOST_CHECK(scene.curves(mesh->id()).at("translation.x") == between(0.0F, 10.0F));

    // the keyed frames of a set of items come back rising, each once
    BOOST_CHECK(scene.curve(light->id(), "emission.red", between(0.0F, 1.0F)));
    const std::vector<float> frames = scene.keyedFrames(scene.items());
    BOOST_REQUIRE_EQUAL(frames.size(), 2U);
    BOOST_CHECK_EQUAL(frames[0], 1.0F);
    BOOST_CHECK_EQUAL(frames[1], 11.0F);

    // an empty curve removes one, and removing an item takes its curves
    BOOST_CHECK(scene.curve(mesh->id(), "translation.x", v3d::animation::Curve()));
    BOOST_CHECK(scene.curves(mesh->id()).empty());
    scene.remove(light->id());
    scene.add(light);
    BOOST_CHECK(scene.curves(light->id()).empty());
}

BOOST_AUTO_TEST_CASE(scene_evaluate_frame_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> still = emptyMesh();
    mesh->translation(glm::vec3(3.0F, 7.0F, 0.0F));
    still->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    scene.add(mesh);
    scene.add(still);
    scene.curve(mesh->id(), "translation.x", between(0.0F, 10.0F));

    // an evaluation gives what a curve drives its value at the frame, and the rest of the item
    // and every other item what they hold
    const std::uint64_t moving = mesh->revision();
    const std::uint64_t untouched = still->revision();
    const v3d::editor::scene::evaluation::Evaluation late = scene.evaluate(11.0F);
    BOOST_CHECK(position(late, *mesh) == glm::vec3(10.0F, 7.0F, 0.0F));
    BOOST_CHECK(position(late, *still) == glm::vec3(4.0F, 0.0F, 0.0F));
    BOOST_CHECK(glm::vec3(late.placed(mesh->id()).world[3]) == glm::vec3(10.0F, 7.0F, 0.0F));
    BOOST_CHECK_EQUAL(position(scene.evaluate(1.0F), *mesh).x, 0.0F);

    // and changes nothing in the scene
    BOOST_CHECK(mesh->translation() == glm::vec3(3.0F, 7.0F, 0.0F));
    BOOST_CHECK_EQUAL(mesh->revision(), moving);
    BOOST_CHECK_EQUAL(still->revision(), untouched);

    // the current frame is the timeline's
    scene.frame(11);
    BOOST_CHECK_EQUAL(scene.timeline().frame, 11);
    BOOST_CHECK_EQUAL(position(scene.evaluate(), *mesh).x, 10.0F);
}

BOOST_AUTO_TEST_CASE(scene_a_pose_between_keys_is_in_range_test) {
    // each curve is valid at its keys, but they are keyed at different frames and cross between
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(camera);
    scene.add(light);
    v3d::animation::Curve far;
    far.set(1.0F, 20.0F);
    far.set(6.0F, 3.0F);
    far.set(11.0F, 20.0F);
    BOOST_REQUIRE(scene.curve(camera->id(), "lens.near", between(1.0F, 10.0F)));
    BOOST_REQUIRE(scene.curve(camera->id(), "lens.far", far));
    v3d::animation::Curve cone;
    cone.set(1.0F, 0.5F);
    cone.set(6.0F, 0.1F);
    cone.set(11.0F, 0.5F);
    BOOST_REQUIRE(scene.curve(light->id(), "emission.cone", cone));
    BOOST_REQUIRE(scene.curve(light->id(), "emission.delta", between(0.05F, 0.4F)));

    for (const float frame : { 1.0F, 6.0F, 11.0F }) {
        const v3d::editor::scene::evaluation::Evaluation evaluation = scene.evaluate(frame);
        BOOST_CHECK(evaluation.pose(*camera).lens.valid());
        BOOST_CHECK(evaluation.pose(*light).emission.valid());
    }
}

BOOST_AUTO_TEST_CASE(scene_pending_edit_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(light);
    scene.curve(light->id(), "translation.x", between(0.0F, 10.0F));
    scene.curve(light->id(), "emission.intensity", between(1.0F, 3.0F));
    scene.frame(1);

    // an edit to a keyed property shows at the current frame, over the curve, and an edit to
    // another property of the same item does not make the keyed ones pending
    light->translation(glm::vec3(5.0F, 2.0F, 0.0F));
    BOOST_CHECK(position(scene.evaluate(), *light) == glm::vec3(5.0F, 2.0F, 0.0F));
    BOOST_CHECK_EQUAL(scene.evaluate().pose(*light).emission.intensity, 1.0F);

    // it is not part of the animation, so an evaluation of a frame does not see it
    BOOST_CHECK_EQUAL(position(scene.evaluate(1.0F), *light).x, 0.0F);

    // setting the frame drops it, the same frame included, and the item keeps its value
    scene.frame(1);
    BOOST_CHECK(position(scene.evaluate(), *light) == glm::vec3(0.0F, 2.0F, 0.0F));
    BOOST_CHECK_EQUAL(light->translation().x, 5.0F);

    // an item added after the frame was set has its edits pending from when it was added
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    scene.add(mesh);
    scene.curve(mesh->id(), "scale.y", between(1.0F, 2.0F));
    BOOST_CHECK_EQUAL(scene.evaluate().pose(*mesh).placement.scale.y, 1.0F);
    mesh->scale(glm::vec3(4.0F));
    BOOST_CHECK_EQUAL(scene.evaluate().pose(*mesh).placement.scale.y, 4.0F);
}

BOOST_AUTO_TEST_CASE(scene_pending_rotation_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    scene.add(mesh);
    scene.curve(mesh->id(), "rotation.z", between(0.0F, 90.0F));
    scene.frame(11);

    // a turn about x changes the angles the rotation reads as, so the whole rotation is
    // pending, the keyed angle about z with it
    const glm::quat turned = v3d::editor::scene::fromEuler(glm::vec3(30.0F, 0.0F, 0.0F), v3d::editor::scene::item::Item::Order::XYZ);
    mesh->rotation(turned);
    BOOST_CHECK(scene.evaluate().pose(*mesh).placement.rotation == turned);
    scene.frame(11);
    const glm::quat keyed = scene.evaluate().pose(*mesh).placement.rotation;
    BOOST_CHECK_SMALL(std::abs(glm::dot(keyed, v3d::editor::scene::fromEuler(glm::vec3(30.0F, 0.0F, 90.0F), v3d::editor::scene::item::Item::Order::XYZ))) - 1.0F, 0.0001F);
}

BOOST_AUTO_TEST_CASE(scene_timeline_test) {
    v3d::editor::scene::Scene scene;
    BOOST_CHECK(scene.timeline() == v3d::editor::scene::Timeline());
    BOOST_CHECK(scene.timeline().valid());

    scene.timeline({ .rate = 30.0F, .start = 10, .end = 40, .frame = 12 });
    BOOST_CHECK_EQUAL(scene.timeline().frame, 12);

    // a closed document's timeline is the default one
    scene.clear();
    BOOST_CHECK(scene.timeline() == v3d::editor::scene::Timeline());

    const v3d::editor::scene::Timeline still{ .rate = 0.0F };
    const v3d::editor::scene::Timeline backwards{ .start = 5, .end = 4 };
    const v3d::editor::scene::Timeline outside{ .frame = 500 };
    BOOST_CHECK(!still.valid());
    BOOST_CHECK(!backwards.valid());
    BOOST_CHECK(!outside.valid());
}

BOOST_AUTO_TEST_CASE(scene_uppermost_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Group> inner = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> deep = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> loose = emptyMesh();
    scene.add(group);
    scene.add(inner);
    scene.add(deep);
    scene.add(loose);
    scene.parent(inner->id(), group->id());
    scene.parent(deep->id(), inner->id());

    // an item beneath another of the set, at any depth, is left out, and the order is kept
    const v3d::editor::scene::Items top = scene.uppermost({ deep, loose, group, boost::shared_ptr<v3d::editor::scene::item::Item>() });
    BOOST_REQUIRE_EQUAL(top.size(), 2U);
    BOOST_CHECK(top[0] == loose);
    BOOST_CHECK(top[1] == group);

    // and an item whose ancestors are not in the set is kept
    const v3d::editor::scene::Items alone = scene.uppermost({ deep });
    BOOST_REQUIRE_EQUAL(alone.size(), 1U);
    BOOST_CHECK(alone[0] == deep);
}

BOOST_AUTO_TEST_CASE(scene_revision_test) {
    v3d::editor::scene::Scene scene;
    const v3d::editor::scene::Scene other;

    // two scenes never share a revision, and reading one changes nothing
    BOOST_CHECK(!(scene.revision() == other.revision()));
    BOOST_CHECK(scene.revision() == scene.revision());

    // every change to the scene or to an item it holds moves its revision to one it has not had,
    // a removal followed by edits included
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> gone = emptyMesh();
    std::vector<v3d::editor::scene::Scene::Revision> seen{ scene.revision() };
    const auto moved = [&scene, &seen](const char* what) {
        BOOST_TEST_CONTEXT(what) {
            const v3d::editor::scene::Scene::Revision now = scene.revision();
            BOOST_CHECK(std::ranges::none_of(seen, [&now](const v3d::editor::scene::Scene::Revision& before) { return before == now; }));
            seen.push_back(now);
        }
    };
    scene.add(group);
    moved("add");
    scene.add(mesh);
    moved("add another");
    scene.add(gone);
    moved("add a third");
    gone->translate(glm::vec3(5.0F, 0.0F, 0.0F));
    moved("move the third");
    scene.remove(gone->id());
    moved("remove the third");
    mesh->translate(glm::vec3(1.0F, 0.0F, 0.0F));
    moved("move one");
    mesh->geometry()->touch();
    moved("change its geometry");
    scene.parent(mesh->id(), group->id());
    moved("link");
    scene.curve(mesh->id(), "translation.x", between(0.0F, 10.0F));
    moved("key");
    scene.frame(4);
    moved("frame");
    v3d::editor::scene::Timeline timeline = scene.timeline();
    timeline.end = 50;
    scene.timeline(timeline);
    moved("timeline");
    v3d::editor::scene::RenderSettings settings = scene.renderSettings();
    settings.samples = 3;
    scene.renderSettings(settings);
    moved("settings");
    scene.length(v3d::editor::scene::Length::Inch);
    moved("unit");
    scene.clear();
    moved("clear");
}

BOOST_AUTO_TEST_CASE(scene_evaluation_is_kept_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    scene.add(mesh);
    scene.curve(mesh->id(), "translation.x", between(0.0F, 10.0F));
    scene.frame(1);

    // an evaluation kept for a frame is not given for another frame, nor for the same frame
    // without the pending edits
    BOOST_CHECK_EQUAL(position(scene.evaluate(), *mesh).x, 0.0F);
    BOOST_CHECK_EQUAL(position(scene.evaluate(11.0F), *mesh).x, 10.0F);
    mesh->translation(glm::vec3(6.0F, 0.0F, 0.0F));
    BOOST_CHECK_EQUAL(position(scene.evaluate(1.0F), *mesh).x, 0.0F);

    // nor once an item changes in place, though the scene was not told of it
    BOOST_CHECK_EQUAL(position(scene.evaluate(), *mesh).x, 6.0F);
    mesh->translation(glm::vec3(7.0F, 0.0F, 0.0F));
    BOOST_CHECK_EQUAL(position(scene.evaluate(), *mesh).x, 7.0F);

    // nor once an item is removed and another added
    const unsigned int id = mesh->id();
    scene.remove(id);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> next = emptyMesh();
    next->translation(glm::vec3(2.0F, 0.0F, 0.0F));
    scene.add(next);
    const v3d::editor::scene::evaluation::Evaluation after = scene.evaluate();
    BOOST_CHECK_EQUAL(position(after, *next).x, 2.0F);
    BOOST_CHECK(glm::vec3(after.placed(id).world[3]) == glm::vec3(0.0F));
}

BOOST_AUTO_TEST_CASE(scene_add_twice_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();

    // an item already in the scene is not added again, and keeps its id and its name
    const unsigned int id = scene.add(mesh);
    BOOST_CHECK_EQUAL(scene.add(mesh), id);
    BOOST_CHECK_EQUAL(scene.count(), 1U);
    BOOST_CHECK_EQUAL(mesh->name(), "Mesh");
    BOOST_CHECK(scene.remove(id));
    BOOST_CHECK(!scene.item(id));
    BOOST_CHECK_EQUAL(scene.count(), 0U);
}

/**
 * Two mesh items share a geometry by showing the same one, and the scene lists each item that
 * shows it, in its order. An edit of the geometry moves the revision of both.
 **/
BOOST_AUTO_TEST_CASE(scene_shared_geometry_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::brep::BRep> shared = boost::make_shared<v3d::brep::BRep>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(shared);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> other = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(shared);
    scene.add(first);
    scene.add(other);
    scene.add(second);

    BOOST_CHECK(scene.sharing(shared.get()) == (v3d::editor::scene::Meshes{ first, second }));
    BOOST_CHECK(scene.sharing(other->geometry().get()) == (v3d::editor::scene::Meshes{ other }));
    BOOST_CHECK(scene.sharing(nullptr).empty());

    const std::uint64_t firstBefore = first->revision();
    const std::uint64_t secondBefore = second->revision();
    shared->addVertex(v3d::brep::Vertex());
    BOOST_CHECK_GT(first->revision(), firstBefore);
    BOOST_CHECK_GT(second->revision(), secondBefore);

    // taken out of the scene, an item shares with none of it
    scene.remove(second->id());
    BOOST_CHECK(scene.sharing(shared.get()) == (v3d::editor::scene::Meshes{ first }));
}

/**
 * A mesh item given other geometry shows it, and its revision moves up, though the geometry it
 * takes has changed fewer times than the one it lets go.
 **/
BOOST_AUTO_TEST_CASE(scene_mesh_takes_geometry_test) {
    const boost::shared_ptr<v3d::brep::BRep> worked = boost::make_shared<v3d::brep::BRep>();
    for (int added = 0; added < 5; added++) {
        worked->addVertex(v3d::brep::Vertex());
    }
    const boost::shared_ptr<v3d::brep::BRep> fresh = boost::make_shared<v3d::brep::BRep>();
    v3d::editor::scene::item::Mesh mesh(worked);

    std::uint64_t before = mesh.revision();
    mesh.geometry(fresh);
    BOOST_CHECK(mesh.geometry() == fresh);
    BOOST_CHECK_GT(mesh.revision(), before);

    before = mesh.revision();
    mesh.geometry(worked);
    BOOST_CHECK_GT(mesh.revision(), before);
    before = mesh.revision();
    mesh.geometry(fresh);
    BOOST_CHECK_GT(mesh.revision(), before);

    // an empty pointer is an empty mesh
    mesh.geometry(boost::shared_ptr<v3d::brep::BRep>());
    BOOST_REQUIRE(mesh.geometry());
    BOOST_CHECK_EQUAL(mesh.geometry()->vertexCount(), 0U);
}

};  // namespace
