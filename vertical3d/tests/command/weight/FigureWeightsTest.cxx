/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace weight = v3d::editor::command::weight;
using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::Mesh;
using Names = std::vector<std::string>;
using Points = std::vector<Index>;

/**
 * A puppet whose torso is a strip of four squares bound to the body and the arm, and a mesh item
 * with a copy of the strip's geometry. The strip's points go up across it, a column at a time.
 **/
struct Twins : v3d::editor::test::Puppet {
    Twins() {
        body->length(1.0F);
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        arm->length(1.0F);
        run(figure::makeMesh(torso(), strip()));
        run(figure::bindRegion(torso(), {}));
        item = boost::make_shared<Mesh>(boost::make_shared<BRep>(*mesh().geometry));
        item->name("Item");
        scene->add(item);
        all.resize(mesh().geometry->vertexCount());
        std::iota(all.begin(), all.end(), Index{ 0 });
    }

    static figure::Tracing strip() {
        figure::Tracing tracing;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float x = static_cast<float>(column) * 0.5F;
            tracing.points.insert(tracing.points.end(), { glm::vec2(x, -0.25F), glm::vec2(x, 0.25F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                tracing.triangles.insert(tracing.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return tracing;
    }

    figure::Change::Subject torso() const {
        return { .scene = scene, .figure = figure, .slot = "body", .region = "torso" };
    }

    static void run(const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    weight::Target part() const {
        return { .scene = scene, .part = torso() };
    }

    weight::Target whole() const {
        return { .scene = scene, .mesh = item };
    }

    const flat::Mesh& mesh() const {
        return std::get<flat::Mesh>(figure->setup().attachments.front().shape);
    }

    /** The groups the strip's joints follow. **/
    Names followed() const {
        Names groups;
        for (const flat::Mesh::Bind& bind : mesh().binds) {
            groups.push_back(bind.group);
        }
        return groups;
    }

    /** Do a change that changes something, and check that an undo and a redo go over it. **/
    void done(const weight::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(!(*made)->empty(), (*made)->said());
        const flat::Setup before = figure->setup();
        (*made)->redo();
        const flat::Setup after = figure->setup();
        (*made)->undo();
        BOOST_CHECK(figure->setup() == before);
        (*made)->redo();
        BOOST_CHECK(figure->setup() == after);
    }

    static std::string refused(const weight::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    boost::shared_ptr<Mesh> item;
    Points all;
};

BOOST_AUTO_TEST_SUITE(figure_weights_test)

/**
 * Each change gives a figure's mesh the groups and the weights it gives a mesh item of the same
 * geometry. An undo of one gives the figure back exactly what it held.
 **/
BOOST_FIXTURE_TEST_CASE(a_figures_mesh_is_weighed_as_an_item_is, Twins) {
    v3d::type::geometry::Plane middle;
    middle.set(glm::vec3(1.0F, 0.0F, 0.0F), 1.0F);
    using Make = std::function<weight::Change::Made(const weight::Target& target)>;
    const std::vector<std::pair<std::string, Make>> changes{
        { "add a group", [](const auto& target) { return weight::addGroup(target, "cuff.L"); } },
        { "set", [](const auto& target) { return weight::set(target, { .points = { 2, 3, 4 } }, "cuff.L", 0.4F); } },
        { "set a locked", [](const auto& target) { return weight::set(target, { .points = { 0, 1 }, .locked = { "arm" } }, "cuff.L", 0.3F); } },
        { "add", [](const auto& target) { return weight::add(target, { .points = { 4, 5 } }, "arm", 0.25F); } },
        { "scale", [](const auto& target) { return weight::scale(target, { .points = { 5, 6 }, .whole = false }, "arm", 0.5F); } },
        { "smooth", [this](const auto& target) { return weight::smooth(target, { .points = all }, "", 0.5F); } },
        { "mirror", [&](const auto& target) { return weight::mirror(target, { .points = all }, { .from = "cuff.L", .plane = middle }); } },
        { "limit", [this](const auto& target) { return weight::limit(target, { .points = all }, 2); } },
        { "prune", [this](const auto& target) { return weight::prune(target, { .points = all }, 0.45F); } },
        { "scale one", [](const auto& target) { return weight::scale(target, { .points = { 0 }, .whole = false }, "body", 0.5F); } },
        { "normalize", [this](const auto& target) { return weight::normalize(target, { .points = all }); } },
        { "reorder", [](const auto& target) { return weight::reorderGroup(target, "arm", 0); } },
        { "rename", [](const auto& target) { return weight::renameGroup(target, { .group = "arm", .name = "body" }); } },
        { "remove", [](const auto& target) { return weight::removeGroup(target, "body"); } } };
    for (const auto& [name, make] : changes) {
        BOOST_TEST_CONTEXT(name) {
            done(make(whole()));
            done(make(part()));
            BOOST_CHECK(mesh().geometry->groups() == item->geometry()->groups());
            BOOST_CHECK(mesh().geometry->attributes() == item->geometry()->attributes());
        }
    }
}

/**
 * A figure's mesh weighed by its joints has the weights that a skin gives a mesh item of its shape,
 * where a joint reaches every point.
 **/
BOOST_FIXTURE_TEST_CASE(joints_weigh_a_figures_mesh_as_a_skin_does, Twins) {
    const v3d::editor::command::skin::Weighing weighing{ .points = all, .spread = { .resolution = 32, .falloff = 1.0F } };
    v3d::editor::scene::deform::Skinning skinning;
    for (const flat::Mesh::Bind& bind : mesh().binds) {
        skinning.binds.push_back({ .group = bind.group, .joint = bind.joint, .matrix = flat::inSpace(bind.matrix) });
    }
    const auto weighed = v3d::editor::command::skin::weighByJoints(item->geometry().get(), *scene, skinning, weighing);
    BOOST_REQUIRE_MESSAGE(weighed.has_value(), (weighed ? std::string() : weighed.error().reason));
    BOOST_CHECK(weighed->unreached.empty());
    done(weight::Change::of(figure::mesh::automatic(torso(), weighing)));
    BOOST_CHECK(mesh().geometry->attributes() == item->geometry()->attributes());
}

/**
 * A joint goes on following a group that is given another name, and follows none that is removed.
 **/
BOOST_FIXTURE_TEST_CASE(joints_follow_a_group_by_its_new_name, Twins) {
    BOOST_REQUIRE((followed() == Names{ "body", "arm" }));
    const std::int64_t joint = mesh().binds[1].joint;
    done(weight::renameGroup(part(), { .group = "arm", .name = "sleeve" }));
    BOOST_CHECK((followed() == Names{ "body", "sleeve" }));
    BOOST_CHECK_EQUAL(mesh().binds[1].joint, joint);
    done(weight::removeGroup(part(), "body"));
    BOOST_CHECK((followed() == Names{ "sleeve" }));
    BOOST_CHECK_EQUAL(mesh().binds.front().joint, joint);
    done(weight::removeGroup(part(), "sleeve"));
    BOOST_CHECK(mesh().binds.empty());
}

/**
 * Weights are copied from an item to a figure's mesh, and back, where the current frame shows them.
 **/
BOOST_FIXTURE_TEST_CASE(weights_are_copied_between_the_two_kinds, Twins) {
    figure->translation(glm::vec3(3.0F, 1.0F, 0.5F));
    body->pose({ .own = { .translation = glm::vec2(2.0F, 0.0F) }, .rest = body->pose().rest });
    item->translation(glm::vec3(5.0F, 1.0F, 0.5F));
    done(weight::set(whole(), { .points = { 0, 7 } }, "arm", 0.75F));
    done(weight::copyFrom(part(), { .points = all }, whole()));
    BOOST_CHECK(mesh().geometry->groups() == item->geometry()->groups());
    for (const Index point : all) {
        BOOST_CHECK_SMALL(v3d::brep::weight::weightOf(*mesh().geometry, point, 1) - v3d::brep::weight::weightOf(*item->geometry(), point, 1), 1.0e-4F);
    }
    done(weight::addGroup(part(), "cuff"));
    done(weight::set(part(), { .points = { 9 } }, "cuff", 1.0F));
    // a unit to the left, the item's last points are two columns from the end
    item->translation(glm::vec3(4.0F, 1.0F, 0.5F));
    done(weight::copyFrom(whole(), { .points = all }, part()));
    BOOST_CHECK((item->geometry()->groups() == Names{ "body", "arm", "cuff" }));
    BOOST_CHECK_SMALL(v3d::brep::weight::weightOf(*item->geometry(), 7, 1) - v3d::brep::weight::weightOf(*mesh().geometry, 3, 1), 1.0e-4F);
    BOOST_CHECK_SMALL(v3d::brep::weight::weightOf(*item->geometry(), 9, 2), 1.0e-4F);

    BOOST_CHECK_EQUAL(refused(weight::copyFrom(part(), { .points = all }, part())), "copy weights: another mesh to copy from is given");
    figure->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(refused(weight::copyFrom(whole(), { .points = all }, part())), "copy weights: torso is scaled to nothing on an axis");
}

/**
 * A linked mesh has its source's weights, so a change names the source. What is no mesh, and what
 * is not there, are refused too.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_is_refused_with_its_source, Twins) {
    run(figure::linkMesh(torso(), {}, { .slot = "arm", .name = "coat" }));
    const auto in = [this](const std::string& slot, const std::string& region) {
        return weight::Target{ .scene = scene, .part = figure::Change::Subject{ .scene = scene, .figure = figure, .slot = slot, .region = region } };
    };
    const std::string linked = "coat is linked to torso of the slot body, which is weighed instead";
    BOOST_CHECK_EQUAL(refused(weight::addGroup(in("arm", "coat"), "cuff")), "add weight group: " + linked);
    BOOST_CHECK_EQUAL(refused(weight::copyFrom(whole(), { .points = all }, in("arm", "coat"))), "copy weights: " + linked);
    BOOST_CHECK_EQUAL(refused(weight::normalize(in("arm", "fist"), { .points = all })), "normalize weights: fist is a region and not a mesh");
    BOOST_CHECK_EQUAL(refused(weight::normalize(in("leg", "fist"), { .points = all })), "normalize weights: " + figure->name() + " has no slot called leg");
    BOOST_CHECK_EQUAL(refused(weight::set(part(), { .points = { 0 } }, "cuff", 1.0F)), "set weights: torso has no weight group called cuff");
    BOOST_CHECK(!weight::Target{}.geometry().has_value());
}

/**
 * The selected points of a figure's mesh are found by their own numbers, those at the ends of a
 * selected edge with them. A point is weighed only by a group that follows a joint.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_told_by_the_meshs_own_numbers, Twins) {
    // a second mesh, whose points are numbered after the first one's
    const figure::Change::Subject wave{ .scene = scene, .figure = figure, .slot = "arm", .region = "wave" };
    run(figure::makeMesh(wave, {}));
    const weight::Target second{ .scene = scene, .part = wave };
    BOOST_CHECK(part().selected().empty());
    const Index first = flat::outline::firstPoint(figure->setup(), 1);
    BOOST_REQUIRE_EQUAL(first, all.size());
    scene->components().replace(figure->id(), Component::Vertex, { 3, first + 2 });
    BOOST_CHECK((part().selected() == Points{ 3 }));
    BOOST_CHECK((second.selected() == Points{ 2 }));
    scene->components().replace(figure->id(), Component::Edge, { 0 });
    BOOST_CHECK_GE(part().selected().size(), 2U);
    BOOST_CHECK((second.selected() == Points{ 2 }));

    BOOST_CHECK(part().unweighted().empty());
    BOOST_CHECK_EQUAL(second.unweighted().size(), 4U);
    done(weight::addGroup(part(), "loose"));
    done(weight::set(part(), { .points = { 4 } }, "loose", 1.0F));
    BOOST_CHECK((part().unweighted() == Points{ 4 }));
    done(weight::set(whole(), { .points = { 4 }, .whole = false }, "body", 0.0F));
    done(weight::set(whole(), { .points = { 4 }, .whole = false }, "arm", 0.0F));
    BOOST_CHECK((whole().unweighted() == Points{ 4 }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
