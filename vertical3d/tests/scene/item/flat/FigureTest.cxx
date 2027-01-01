/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::Puppet;

BOOST_AUTO_TEST_SUITE(figure_test)

/**
 * A new figure has a default skin, which takes an id when the figure is added to a scene and keeps
 * it when the figure is taken out and put back.
 **/
BOOST_AUTO_TEST_CASE(a_new_figure_has_a_default_skin) {
    const boost::shared_ptr<flat::Figure> figure = boost::make_shared<flat::Figure>();
    BOOST_REQUIRE_EQUAL(figure->setup().skins.size(), 1U);
    BOOST_CHECK_EQUAL(figure->setup().skins.front().id, 0);
    v3d::editor::scene::Scene scene;
    scene.add(figure);
    BOOST_CHECK_EQUAL(figure->name(), "Figure");
    const std::int64_t id = figure->setup().skins.front().id;
    BOOST_CHECK_GT(id, 0);
    BOOST_CHECK_NE(id, figure->documentId());
    BOOST_CHECK_GT(scene.nextDocumentId(), id);
    scene.remove(figure->id());
    scene.add(figure);
    BOOST_CHECK_EQUAL(figure->setup().skins.front().id, id);
}

/**
 * A change to a record moves the scene's revision, the figure's and that record's, and no other
 * record's. A new draw order moves no record's.
 **/
BOOST_AUTO_TEST_CASE(a_change_moves_the_revision_of_its_record) {
    const Puppet puppet;
    const flat::Setup first = puppet.figure->setup();
    const auto everyId = [&first]() {
        std::vector<std::int64_t> ids;
        ids.reserve(first.slots.size() + first.attachments.size() + 1);
        for (const flat::Slot& slot : first.slots) {
            ids.push_back(slot.id);
        }
        for (const flat::Attachment& attachment : first.attachments) {
            ids.push_back(attachment.id);
        }
        ids.push_back(first.skins.front().id);
        return ids;
    }();
    const std::vector<std::pair<std::int64_t, std::function<void(flat::Setup*)>>> changes{
        { first.slots[0].id, [](flat::Setup* setup) { setup->slots[0].colour.a = 0.5F; } },
        { first.slots[0].id, [](flat::Setup* setup) { setup->slots[0].dark.reset(); } },
        { first.slots[1].id, [](flat::Setup* setup) { setup->slots[1].blend = flat::Blend::Screen; } },
        { first.slots[1].id, [](flat::Setup* setup) { setup->slots[1].shows.clear(); } },
        { first.attachments[0].id, [](flat::Setup* setup) { std::get<flat::Region>(setup->attachments[0].shape).rotation = 10.0F; } },
        { first.attachments[2].id, [](flat::Setup* setup) { setup->attachments[2].name = "open"; } },
        { first.skins.front().id, [](flat::Setup* setup) { setup->skins.front().attachments.pop_back(); } },
        { 0, [](flat::Setup* setup) { std::swap(setup->slots[0], setup->slots[1]); } },
    };
    for (const auto& [changed, change] : changes) {
        const flat::Setup was = puppet.figure->setup();
        std::vector<std::uint64_t> before;
        before.reserve(everyId.size());
        for (const std::int64_t id : everyId) {
            before.push_back(puppet.figure->revisionOf(id));
        }
        const v3d::editor::scene::Scene::Revision scene = puppet.scene->revision();
        flat::Setup next = was;
        change(&next);
        BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), next).has_value());
        BOOST_CHECK(puppet.scene->revision() != scene);
        BOOST_CHECK(puppet.figure->setup() == next);
        for (std::size_t index = 0; index < everyId.size(); index++) {
            BOOST_CHECK_EQUAL(puppet.figure->revisionOf(everyId[index]) > before[index], everyId[index] == changed);
        }
        BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), was).has_value());
    }
    BOOST_CHECK_EQUAL(puppet.figure->revisionOf(9999), 0U);
}

/**
 * A mesh that cannot be shown, and a linked mesh with no mesh to take its shape from, are refused
 * by name.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_that_cannot_be_shown_is_refused) {
    const Puppet puppet;
    const v3d::editor::command::figure::Change::Subject subject{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    const auto meshed = v3d::editor::command::figure::makeMesh(subject, {});
    BOOST_REQUIRE(meshed.has_value());
    (*meshed)->redo();
    const auto bound = v3d::editor::command::figure::bindRegion(subject, {});
    BOOST_REQUIRE(bound.has_value());
    (*bound)->redo();
    const flat::Setup was = puppet.figure->setup();
    const auto wrong = [&was, &puppet](const std::function<void(flat::Mesh*)>& change) {
        flat::Setup setup = was;
        flat::Mesh* const mesh = std::get_if<flat::Mesh>(&setup.attachments[0].shape);
        BOOST_REQUIRE(mesh != nullptr);
        mesh->geometry = boost::make_shared<v3d::brep::BRep>(*mesh->geometry);
        change(mesh);
        const auto taken = puppet.scene->setup(puppet.figure->id(), setup);
        return taken ? std::string() : taken.error().reason;
    };
    const std::string name = "the attachment 'torso' of the slot 'body' ";
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* /*mesh*/) {}), "");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->geometry.reset(); }), name + "has no geometry");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->geometry = boost::make_shared<v3d::brep::BRep>(); }), name + "has no faces");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->geometry->vertex(1)->point(glm::vec3(0.0F, 0.0F, 0.5F)); }), name + "has a point that is not in the figure's plane");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->geometry->attributes().remove(v3d::brep::Attributes::UV); }), name + "has no UVs");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->geometry->attributes().values<glm::vec2>(v3d::brep::Attributes::UV)->front().x = std::nanf(""); }),
        name + "has a UV that is not finite");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->images.clear(); }), name + "has no image to show");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->colour.r = std::nanf(""); }), name + "has a colour that is not finite");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->images = { 9000 }; }), name + "shows an image the document does not hold");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->binds[1].group = "leg"; }), name + "binds the weight group 'leg', which it does not have");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->binds[1].joint = mesh->binds[0].joint; }), name + "binds a weight group or a joint twice");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->binds[1].matrix = glm::mat3(0.0F); }), name + "binds the weight group 'arm' with a matrix that cannot be used");
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) { mesh->binds[1].joint = 9000; }), name + "is bound to a joint that is not in the figure");
    // each corner of its own UV is a point of its own to the engine
    BOOST_CHECK_EQUAL(wrong([](flat::Mesh* mesh) {
        v3d::brep::BRep::Snapshot parts = mesh->geometry->snapshot();
        parts.vertices.resize(65537, parts.vertices.front());
        parts.attributes.reset(v3d::brep::Domain::Point, parts.vertices.size());
        mesh->geometry->restore(parts);
    }), name + "has more than 65536 points");

    flat::Setup linked = was;
    const auto refused = [&linked, &puppet](const flat::LinkedMesh& mesh) {
        linked.attachments[1].shape = mesh;
        const auto taken = puppet.scene->setup(puppet.figure->id(), linked);
        return taken ? std::string() : taken.error().reason;
    };
    const std::vector<std::int64_t> images = was.attachments[0].images();
    const std::string wave = "the attachment 'wave' of the slot 'arm' ";
    BOOST_CHECK_EQUAL(refused({ .source = was.attachments[0].id, .images = images }), "");
    BOOST_CHECK_EQUAL(refused({ .source = was.attachments[0].id }), wave + "has no image, or a number that is not finite");
    for (const std::int64_t source : { was.attachments[1].id, was.attachments[2].id, std::int64_t{ 9000 } }) {
        BOOST_CHECK_EQUAL(refused({ .source = source, .images = images }), wave + "is linked to an attachment that is not a mesh of the figure");
    }
}

/**
 * A weld names another mesh of the figure once, by a distance that can be measured, and none takes
 * weights from itself through others.
 **/
BOOST_AUTO_TEST_CASE(a_weld_that_cannot_be_applied_is_refused) {
    const Puppet puppet;
    namespace figure = v3d::editor::command::figure;
    for (const auto& [slot, region] : { std::pair("body", "torso"), std::pair("arm", "wave"), std::pair("arm", "fist") }) {
        const auto made = figure::makeMesh({ .scene = puppet.scene, .figure = puppet.figure, .slot = slot, .region = region }, {});
        BOOST_REQUIRE(made.has_value());
        (*made)->redo();
    }
    const flat::Setup was = puppet.figure->setup();
    const auto refused = [&](const std::vector<std::vector<flat::Mesh::Weld>>& welds) {
        flat::Setup setup = was;
        for (std::size_t each = 0; each < welds.size(); each++) {
            std::get<flat::Mesh>(setup.attachments[each].shape).welds = welds[each];
        }
        const auto taken = puppet.scene->setup(puppet.figure->id(), setup);
        return taken ? std::string() : taken.error().reason;
    };
    const std::int64_t torso = was.attachments[0].id;
    const std::int64_t wave = was.attachments[1].id;
    const std::int64_t fist = was.attachments[2].id;
    const std::string name = "the attachment 'torso' of the slot 'body' ";
    BOOST_CHECK_EQUAL(refused({ { { .source = wave, .distance = 0.5F }, { .source = fist } }, { { .source = fist } } }), "");
    BOOST_CHECK_EQUAL(refused({ { { .source = wave }, { .source = wave } } }), name + "is welded to one mesh twice");
    for (const float distance : { -0.5F, std::nanf("") }) {
        BOOST_CHECK_EQUAL(refused({ { { .source = wave, .distance = distance } } }), name + "has a weld whose distance is not a number from 0 up");
    }
    BOOST_CHECK_EQUAL(refused({ { { .source = was.slots[0].id } } }), name + "is welded to an attachment that is not a mesh of the figure");
    const std::string loop = name + "is welded in a loop, and would take its weights from itself";
    BOOST_CHECK_EQUAL(refused({ { { .source = torso } } }), loop);
    BOOST_CHECK_EQUAL(refused({ { { .source = wave } }, { { .source = fist } }, { { .source = torso } } }), loop);
}

/**
 * Records that do not agree, or that refer to what is not there, are refused by name and change
 * nothing.
 **/
BOOST_AUTO_TEST_CASE(records_that_do_not_agree_are_refused) {
    const Puppet puppet;
    const flat::Setup was = puppet.figure->setup();
    const std::uint64_t revision = puppet.figure->revision();
    const std::vector<std::pair<std::string, std::function<void(flat::Setup*)>>> wrongs{
        { "no default skin", [](flat::Setup* setup) { setup->skins.clear(); } },
        { "two slots are named 'arm'", [](flat::Setup* setup) { setup->slots[1].name = "arm"; } },
        { "a slot has no name", [](flat::Setup* setup) { setup->slots[1].name.clear(); } },
        { "the slot 'body' has no id of its own", [](flat::Setup* setup) { setup->slots[1].id = setup->slots[0].id; } },
        { "the slot 'body' has a colour that is not finite", [](flat::Setup* setup) { setup->slots[1].colour.g = std::nanf(""); } },
        { "the slot 'body' shows 'arms' at rest, which no skin gives it", [](flat::Setup* setup) { setup->slots[1].shows = "arms"; } },
        { "the slot 'body' stands on a joint that is not in the figure", [&puppet](flat::Setup* setup) { setup->slots[1].joint = puppet.figure->documentId(); } },
        { "the slot 'body' has an id the document has not given", [](flat::Setup* setup) {
            setup->slots[1].id = 9000;
            setup->attachments[0].slot = 9000;
        } },
        { "'torso' is on a slot the figure does not have", [](flat::Setup* setup) { setup->attachments[0].slot = 9000; } },
        { "'torso' of the slot 'body' has no id of its own", [](flat::Setup* setup) { setup->attachments[0].id = setup->slots[0].id; } },
        { "an attachment has no name", [](flat::Setup* setup) { setup->attachments[0].name.clear(); } },
        { "has no image, no size, or", [](flat::Setup* setup) { std::get<flat::Region>(setup->attachments[0].shape).images.clear(); } },
        { "has no image, no size, or", [](flat::Setup* setup) { std::get<flat::Region>(setup->attachments[0].shape).size.x = 0.0F; } },
        { "has no image, no size, or", [](flat::Setup* setup) { std::get<flat::Region>(setup->attachments[0].shape).shown = 1; } },
        { "shows an image the document does not hold", [](flat::Setup* setup) { std::get<flat::Region>(setup->attachments[0].shape).images = { 9000 }; } },
        { "holds an attachment the figure does not have", [](flat::Setup* setup) { setup->skins.front().attachments.push_back(9000); } },
        { "gives the slot 'arm' two attachments named 'wave'", [](flat::Setup* setup) { setup->attachments[2].name = "wave"; } },
        { "owns a joint twice", [&puppet](flat::Setup* setup) { setup->skins.front().joints = { puppet.arm->documentId(), puppet.arm->documentId() }; } },
        { "owns a joint that is not in the figure", [](flat::Setup* setup) { setup->skins.front().joints = { 9000 }; } },
        { "wears a skin it does not have", [](flat::Setup* setup) { setup->worn = 9000; } },
        { "two skins are named 'default'", [](flat::Setup* setup) { setup->skins.push_back({ .id = 1, .name = "default" }); } },
    };
    for (const auto& [reason, wrong] : wrongs) {
        BOOST_TEST_CONTEXT(reason) {
            flat::Setup next = was;
            wrong(&next);
            const auto taken = puppet.scene->setup(puppet.figure->id(), next);
            BOOST_REQUIRE(!taken.has_value());
            BOOST_CHECK_MESSAGE(taken.error().reason.find(reason) != std::string::npos, taken.error().reason);
            BOOST_CHECK(puppet.figure->setup() == was);
            BOOST_CHECK_EQUAL(puppet.figure->revision(), revision);
        }
    }
    BOOST_CHECK(!puppet.scene->setup(puppet.arm->id(), was).has_value());

    // two attachments of a slot can share a name when no skin holds both
    flat::Setup dressed = was;
    dressed.attachments[2].name = "wave";
    dressed.skins.front().attachments.pop_back();
    const std::int64_t id = puppet.scene->nextDocumentId();
    puppet.scene->nextDocumentId(id + 1);
    dressed.skins.push_back({ .id = id, .name = "winter", .attachments = { was.attachments[2].id } });
    BOOST_CHECK(puppet.scene->setup(puppet.figure->id(), dressed).has_value());
}

BOOST_AUTO_TEST_CASE(a_blend_mode_has_a_word) {
    for (const flat::Blend blend : flat::BLENDS) {
        BOOST_CHECK(flat::blendNamed(flat::name(blend)) == blend);
    }
    BOOST_CHECK(!flat::blendNamed("overlay"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
