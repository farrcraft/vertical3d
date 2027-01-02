/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::scenes {
namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::Puppet;

/**
 * Whether a document reads back as a scene: its items, its hierarchy, its images and its next id.
 **/
void readsBack(const Scratch& scratch, const v3d::editor::scene::Scene& scene) {
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    const std::expected<void, v3d::type::Failure> done = reader.read(scratch.path(), &read);
    BOOST_REQUIRE_MESSAGE(done.has_value(), (done.has_value() ? std::string() : done.error().reason));
    BOOST_REQUIRE_EQUAL(read.count(), scene.count());
    for (std::size_t index = 0; index < scene.count(); index++) {
        same(scene.items()[index], read.items()[index]);
        BOOST_CHECK(scene.evaluate().placed(scene.items()[index]->id()).world == read.evaluate().placed(read.items()[index]->id()).world);
    }
    BOOST_REQUIRE_EQUAL(read.images().size(), scene.images().size());
    for (std::size_t index = 0; index < scene.images().size(); index++) {
        BOOST_CHECK(*scene.images()[index] == *read.images()[index]);
    }
    BOOST_CHECK_EQUAL(read.nextDocumentId(), scene.nextDocumentId());
    // what was read is what the document holds, so a write of it changes no row
    BOOST_REQUIRE(reader.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(reader.written().rows, 0U);
    BOOST_CHECK_EQUAL(reader.written().images, 0U);
}

/**
 * A figure and its image are saved and read back as they were, and a save writes only what changed.
 **/
BOOST_AUTO_TEST_CASE(store_saves_a_figure_test) {
    const Scratch scratch("figure");
    const Puppet puppet;
    v3d::editor::store::Scene store(logger());
    const auto saved = [&](std::size_t rows, std::size_t images) {
        const std::expected<void, v3d::type::Failure> done = store.write(scratch.path(), *puppet.scene);
        BOOST_REQUIRE_MESSAGE(done.has_value(), (done.has_value() ? std::string() : done.error().reason));
        BOOST_CHECK_EQUAL(store.written().rows, rows);
        BOOST_CHECK_EQUAL(store.written().images, images);
        readsBack(scratch, *puppet.scene);
    };
    saved(3U, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM slots"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM image_parts"), 3);

    flat::Setup setup = puppet.figure->setup();
    std::swap(setup.slots[0], setup.slots[1]);
    setup.slots[0].dark = glm::vec3(0.5F);
    setup.attachments.pop_back();
    setup.skins.front().attachments.pop_back();
    BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), setup).has_value());
    saved(1U, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments"), 2);

    // a joint moved by itself writes its own row, and the slot on it is still there
    puppet.arm->length(4.0F);
    saved(1U, 0U);

    v3d::editor::scene::image::File moved = *puppet.atlas;
    moved.path = "assets/art/atlas.png";
    BOOST_REQUIRE(puppet.scene->replace(moved).has_value());
    saved(0U, 1U);

    // a removed joint takes its slot, and a removed figure all it holds. Its image stays
    puppet.scene->remove(puppet.arm->id());
    saved(1U, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM slots"), 1);
    puppet.scene->remove(puppet.figure->id());
    saved(0U, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT (SELECT count(*) FROM slots) + (SELECT count(*) FROM attachments) + (SELECT count(*) FROM skins)"), 0);
    BOOST_REQUIRE(puppet.scene->removeImage(puppet.atlas->id));
    saved(0U, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM image_parts"), 0);
}

/**
 * The layers of a painted file come back as they were, and a change to one writes its file again.
 * A part of version 1 is a part of the image itself, and is written as it is now with its file.
 **/
BOOST_AUTO_TEST_CASE(store_saves_the_layers_of_an_image) {
    namespace image = v3d::editor::scene::image;
    const Scratch scratch("figure_layers");
    const Puppet puppet;
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    alter(scratch, "UPDATE image_parts SET type_version = 1, payload = json_remove(payload, '$.layer')");
    readsBack(scratch, *puppet.scene);

    image::File file = *puppet.atlas;
    file.parts[1].area.reset();
    image::Layer torso{ .id = 4294967295U, .name = "T\xC3\xB6rso", .frame = { .corner = glm::ivec2(-2147483647, -7), .size = glm::uvec2(16U, 300000U) },
        .image = "assets/layers/a.png" };
    file.parts[1].layer = torso;
    file.parts[2].area.reset();
    file.parts[2].layer = image::Layer{ .frame = { .corner = glm::ivec2(900, 12) }, .image = "assets/layers/b.png", .missing = true };
    BOOST_REQUIRE(puppet.scene->replace(file).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    BOOST_CHECK_EQUAL(store.written().images, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM image_parts WHERE type_version = 2"), 3);
    readsBack(scratch, *puppet.scene);

    torso.id.reset();
    file.parts[1].layer = torso;
    BOOST_REQUIRE(puppet.scene->replace(file).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    BOOST_CHECK_EQUAL(store.written().images, 1U);
    readsBack(scratch, *puppet.scene);

    const std::vector<std::pair<std::string, std::string>> broken{ { "its layer is not an object", "'$.layer', 3" },
        { "its layer's id is not one", "'$.layer.id', -1" }, { "its layer's id is not one", "'$.layer.id', 4294967296" },
        { "its layer's frame is not four", "'$.layer.frame', json('[1, 2, 3]')" }, { "its layer's frame is not four", "'$.layer.frame', json('[1, 2, -3, 4]')" },
        { "its layer's frame is not four", "'$.layer.frame', json('[2147483648, 2, 3, 4]')" }, { "are not text", "'$.layer.name', 3" },
        { "are not text", "'$.layer.missing', 1" }, { "no image of its own within the project", "'$.layer.image', '../a.png'" },
        { "is both a rectangle and a layer", "'$.area', json('[0, 0, 1, 1]')" }, { "a field its version does not define", "'$.layer.extra', 1" } };
    for (const auto& [reason, change] : broken) {
        BOOST_TEST_CONTEXT(change) {
            const Scratch other("figure_layers_broken");
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(other.path(), *puppet.scene).has_value());
            alter(other, "UPDATE image_parts SET payload = json_set(payload, " + change + ") WHERE name = 'torso'");
            v3d::editor::scene::Scene kept;
            const std::expected<void, v3d::type::Failure> read = boost::make_shared<v3d::editor::store::Scene>(logger())->read(other.path(), &kept);
            BOOST_REQUIRE(!read.has_value());
            BOOST_CHECK_MESSAGE(read.error().reason.find(reason) != std::string::npos, read.error().reason);
        }
    }
}

/**
 * A figure's meshes come back with their geometry, weights and binds, linked meshes with their
 * source, and a mesh item with its own geometry. A geometry is a row of its own that goes once
 * nothing shows it.
 **/
BOOST_AUTO_TEST_CASE(store_saves_the_meshes_of_a_figure) {
    namespace figure = v3d::editor::command::figure;
    const Scratch scratch("figure_meshes");
    const Puppet puppet;
    puppet.scene->add(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube()));
    puppet.arm->pose({ .own = { .rotation = 30.0F }, .rest = { .translation = glm::vec2(0.3F, 0.1F), .rotation = 11.0F } });
    v3d::editor::store::Scene store(logger());
    const auto done = [&](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
        BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
        BOOST_CHECK(!store.written().whole);
        BOOST_CHECK_EQUAL(store.written().rows, 1U);
        readsBack(scratch, *puppet.scene);
        return *made;
    };
    const auto geometries = [&]() { return query(scratch, "SELECT count(*) FROM geometry"); };
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    done(figure::makeMesh(torso, {}));
    BOOST_CHECK_EQUAL(geometries(), 2);
    done(figure::bindRegion(torso, {}));
    done(figure::weighRegion(torso, { .points = { 0, 2 }, .joint = puppet.arm, .weight = 0.3F }));
    done(figure::linkMesh(torso, {}, { .slot = "arm", .name = "patch" }));
    BOOST_CHECK_EQUAL(geometries(), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments WHERE kind = 'mesh'"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments WHERE kind = 'linked'"), 1);

    // a scene that was read goes on from what it read
    v3d::editor::store::Scene again(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(again.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE(again.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(again.written().rows + again.written().geometries, 0U);

    // removed, saved and put back, it is written again
    const boost::shared_ptr<figure::Change> removed = done(figure::removeRegion(torso));
    BOOST_CHECK_EQUAL(geometries(), 1);
    removed->undo();
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    BOOST_CHECK_EQUAL(geometries(), 2);
    readsBack(scratch, *puppet.scene);
}

/**
 * A weld comes back with its source and its distance. A mesh at version 1 has no weld, and reads as
 * it did.
 **/
BOOST_AUTO_TEST_CASE(store_saves_the_welds_of_a_mesh) {
    namespace figure = v3d::editor::command::figure;
    const Scratch scratch("figure_welds");
    const Puppet puppet;
    v3d::editor::store::Scene store(logger());
    const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    const figure::Change::Subject wave{ .scene = puppet.scene, .figure = puppet.figure, .slot = "arm", .region = "wave" };
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    for (const figure::Change::Subject& each : { torso, wave }) {
        done(figure::makeMesh(each, {}));
        done(figure::bindRegion(each, {}));
    }
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments WHERE type_version = 2 AND json_type(payload, '$.welds') = 'array'"), 2);
    alter(scratch, "UPDATE attachments SET type_version = 1, payload = json_remove(payload, '$.welds')");
    readsBack(scratch, *puppet.scene);

    done(figure::mesh::weld(wave, { .slot = "body", .region = "torso" }, 0.75F));
    BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *puppet.scene).has_value());
    readsBack(scratch, *puppet.scene);
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    const flat::Setup& setup = v3d::editor::scene::item::as<flat::Figure>(read.items().front())->setup();
    const std::vector<flat::Mesh::Weld>& welds = std::get<flat::Mesh>(setup.attachments[1].shape).welds;
    BOOST_REQUIRE_EQUAL(welds.size(), 1U);
    BOOST_CHECK_EQUAL(welds.front().source, setup.attachments[0].id);
    BOOST_CHECK_EQUAL(welds.front().distance, 0.75F);

    const std::vector<std::pair<std::string, std::string>> broken{ { "its welds are not a list", "'$.welds', 3" }, { "a weld of it is not an object", "'$.welds[0]', 3" },
        { "a weld of it is not the id of a mesh and a distance", "'$.welds[0].source', 'torso'" },
        { "a weld of it is not the id of a mesh and a distance", "'$.welds[0].distance', 'far'" },
        { "is welded to an attachment that is not a mesh", "'$.welds[0].source', 900" }, { "a field its version does not define", "'$.welds[0].points', 1" } };
    for (const auto& [reason, change] : broken) {
        BOOST_TEST_CONTEXT(change) {
            const Scratch other("figure_welds_broken");
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(other.path(), *puppet.scene).has_value());
            alter(other, "UPDATE attachments SET payload = json_set(payload, " + change + ") WHERE name = 'wave'");
            v3d::editor::scene::Scene kept;
            const std::expected<void, v3d::type::Failure> refused = boost::make_shared<v3d::editor::store::Scene>(logger())->read(other.path(), &kept);
            BOOST_REQUIRE(!refused.has_value());
            BOOST_CHECK_MESSAGE(refused.error().reason.find(reason) != std::string::npos, refused.error().reason);
        }
    }
}

/**
 * A document whose mesh attachment is broken is refused, with a reason that says what is wrong.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_broken_mesh_of_a_figure) {
    namespace figure = v3d::editor::command::figure;
    const std::vector<std::pair<std::string, std::string>> broken{
        { "its geometry is not one the document holds", "UPDATE attachments SET payload = json_set(payload, '$.geometry', 900) WHERE kind = 'mesh'" },
        { "its binds are not a list", "UPDATE attachments SET payload = json_set(payload, '$.binds', 3) WHERE kind = 'mesh'" },
        { "a bind of it is not an object", "UPDATE attachments SET payload = json_set(payload, '$.binds[0]', 3) WHERE kind = 'mesh'" },
        { "a bind of it is not a weight group, a joint and a matrix",
            "UPDATE attachments SET payload = json_set(payload, '$.binds[0].matrix', json('[1, 0, 0]')) WHERE kind = 'mesh'" },
        { "is bound to a joint that is not in the figure", "UPDATE attachments SET payload = json_set(payload, '$.binds[0].joint', 900) WHERE kind = 'mesh'" },
        { "which it does not have", "UPDATE attachments SET payload = json_set(payload, '$.binds[0].group', 'leg') WHERE kind = 'mesh'" },
        { "a number of it is not", "UPDATE attachments SET payload = json_set(payload, '$.colour', 1) WHERE kind = 'mesh'" },
        { "its source is not an id", "UPDATE attachments SET payload = json_set(payload, '$.source', 'torso') WHERE kind = 'linked'" },
        { "is linked to an attachment that is not a mesh", "UPDATE attachments SET payload = json_set(payload, '$.source', slot) WHERE kind = 'linked'" },
        { "it holds geometry no mesh refers to", "DELETE FROM attachments WHERE kind != 'region'; UPDATE slots SET payload = json_set(payload, '$.shows', ''); "
            "UPDATE skins SET payload = json_set(payload, '$.attachments', json('[]'))" },
    };
    for (const auto& [reason, sql] : broken) {
        BOOST_TEST_CONTEXT(sql) {
            const Scratch scratch("figure_mesh_broken");
            const Puppet puppet;
            const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
            const std::vector<std::function<figure::Change::Made()>> makes{ [&]() { return figure::makeMesh(torso, {}); },
                [&]() { return figure::bindRegion(torso, {}); }, [&]() { return figure::linkMesh(torso, {}, { .slot = "arm" }); } };
            for (const auto& make : makes) {
                const figure::Change::Made made = make();
                BOOST_REQUIRE(made.has_value());
                (*made)->redo();
            }
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *puppet.scene).has_value());
            alter(scratch, "PRAGMA foreign_keys = OFF; " + sql);
            v3d::editor::scene::Scene kept;
            const std::expected<void, v3d::type::Failure> read = boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &kept);
            BOOST_REQUIRE(!read.has_value());
            BOOST_CHECK_MESSAGE(read.error().reason.find(reason) != std::string::npos, read.error().reason);
        }
    }
}

/**
 * What gives a slot of a puppet a clip that ends at the other, a box, a point and a path, each
 * bound to both joints but the point.
 **/
std::vector<std::function<v3d::editor::command::figure::Change::Made()>> outlines(const Puppet& puppet) {
    namespace figure = v3d::editor::command::figure;
    const auto on = [&puppet](const std::string& name) {
        return figure::Change::Subject{ .scene = puppet.scene, .figure = puppet.figure, .slot = "arm", .region = name };
    };
    const std::vector<glm::vec2> points{ { 0.0F, 0.1F }, { 1.0F, 0.0F }, { 0.7F, 1.3F } };
    return { [=]() { return figure::addClip(on(""), { .points = points }, { .slot = "body", .outside = true }, "clip"); },
        [=]() { return figure::bindRegion(on("clip"), {}); }, [=]() { return figure::addBox(on(""), { .points = points }, "box"); },
        [=]() { return figure::bindRegion(on("box"), {}); }, [=]() { return figure::addPoint(on(""), glm::vec2(0.3F, -2.0F), 400.0F, "point"); },
        [=]() { return figure::addPath(on(""), { .points = points }, { .closed = true, .constantSpeed = false }, "path"); },
        [=]() { return figure::bindRegion(on("path"), {}); },
        [=]() { return figure::weighRegion(on("path"), { .points = { 1 }, .joint = puppet.body, .weight = 0.3F }); },
        [=]() { return figure::addPath(on(""), { .points = { points[0], points[1] }, .handles = { points[0], points[1], points[2], points[1] } }, {}, "open"); } };
}

/**
 * A clip, a box, a point and a path come back as they were, and so does each after another command.
 **/
BOOST_AUTO_TEST_CASE(store_saves_what_a_slot_shows_without_an_image) {
    const Scratch scratch("figure_outlines");
    const Puppet puppet;
    puppet.arm->pose({ .own = { .rotation = 30.0F }, .rest = { .translation = glm::vec2(0.3F, 0.1F), .rotation = 11.0F } });
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    for (const auto& make : outlines(puppet)) {
        const v3d::editor::command::figure::Change::Made made = make();
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
        BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
        BOOST_CHECK_EQUAL(store.written().rows, 1U);
        readsBack(scratch, *puppet.scene);
    }
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 2);
    for (const char* const kind : { "clip", "box", "point" }) {
        BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments WHERE kind = '" + std::string(kind) + "'"), 1);
    }
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM attachments WHERE kind = 'path'"), 2);
}

/**
 * A document whose clip, box, point or path is broken is refused, with a reason that says what is
 * wrong.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_broken_outline) {
    struct Broken final {
        std::string reason;
        std::string kind;
        std::string path;
        std::string value;
    };
    const std::vector<Broken> broken{ { "its end is not an id", "clip", "$.end", "'body'" }, { "the side it shows is not a boolean", "clip", "$.outside", "1" },
        { "ends at a slot the figure does not have", "clip", "$.end", "900" }, { "ends at its own slot", "clip", "$.end", "slot" },
        { "its geometry is not one the document holds", "box", "$.geometry", "900" }, { "its binds are not a list", "box", "$.binds", "3" },
        { "a number of it is not", "point", "$.rotation", "'right'" }, { "a number of it is not", "point", "$.translation", "json('[1]')" },
        { "is not a boolean", "path", "$.closed", "3" }, { "its points are not a list", "path", "$.points", "3" },
        { "a point of it is not an object", "path", "$.points[0]", "3" },
        { "a point of it is not three places and the types of two handles", "path", "$.points[0].left_type", "'sharp'" },
        { "a point of it is not three places and the types of two handles", "path", "$.points[0].left", "json('[1]')" },
        { "a bind of it is not a joint and a matrix", "path", "$.binds[0].matrix", "json('[1]')" },
        { "is bound to a joint that is not in the figure", "path", "$.binds[0].joint", "900" }, { "its weights are not a list", "path", "$.weights", "3" },
        { "a weight of it is not a joint and a number", "path", "$.weights[0][0].weight", "'half'" } };
    for (const Broken& each : broken) {
        const std::string sql = "UPDATE attachments SET payload = json_set(payload, '" + each.path + "', " + each.value + ") WHERE name = '" + each.kind + "'";
        BOOST_TEST_CONTEXT(sql) {
            const Scratch scratch("figure_outline_broken");
            const Puppet puppet;
            for (const auto& make : outlines(puppet)) {
                const v3d::editor::command::figure::Change::Made made = make();
                BOOST_REQUIRE(made.has_value());
                (*made)->redo();
            }
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *puppet.scene).has_value());
            alter(scratch, sql);
            v3d::editor::scene::Scene kept;
            const std::expected<void, v3d::type::Failure> read = boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &kept);
            BOOST_REQUIRE(!read.has_value());
            BOOST_CHECK_MESSAGE(read.error().reason.find(each.reason) != std::string::npos, read.error().reason);
        }
    }
}

/**
 * A slot that goes from one figure to another keeps its id, and one save writes both figures.
 **/
BOOST_AUTO_TEST_CASE(store_saves_a_slot_that_changes_its_figure) {
    const Scratch scratch("figure_slot_moved");
    const Puppet puppet;
    const boost::shared_ptr<flat::Figure> other = boost::make_shared<flat::Figure>();
    puppet.scene->add(other);
    const boost::shared_ptr<flat::Joint> hook = puppet.joint("hook", other);
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());

    const auto move = [&](const boost::shared_ptr<flat::Figure>& from, const boost::shared_ptr<flat::Joint>& joint) {
        const boost::shared_ptr<flat::Figure> to = v3d::editor::scene::figureWith(*puppet.scene, joint);
        flat::Setup left = from->setup();
        flat::Setup made = to->setup();
        flat::Slot slot = left.slots.back();
        const flat::Attachment attachment = left.attachments.front();
        left.withoutJoints({ slot.joint });
        slot.joint = joint->documentId();
        made.slots.push_back(slot);
        made.attachments.insert(made.attachments.begin(), attachment);
        made.skins.front().attachments.push_back(attachment.id);
        BOOST_REQUIRE(puppet.scene->setup(from->id(), left).has_value());
        BOOST_REQUIRE(puppet.scene->setup(to->id(), made).has_value());
        BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
        BOOST_CHECK(!store.written().whole);
        BOOST_CHECK_EQUAL(store.written().rows, 2U);
        readsBack(scratch, *puppet.scene);
    };
    // whichever of the two is written first
    move(puppet.figure, hook);
    move(other, puppet.body);
}

/**
 * A figure's skins come back with their order, what they hold and own, and which is worn. A skin's
 * row at version 1 has only what it holds, and is written again with its figure.
 **/
BOOST_AUTO_TEST_CASE(store_saves_the_skins_of_a_figure) {
    const Scratch scratch("figure_skins");
    const Puppet puppet;
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    const flat::Setup plain = puppet.figure->setup();
    flat::Setup setup = plain;
    const std::int64_t next = puppet.scene->nextDocumentId();
    puppet.scene->nextDocumentId(next + 2);
    setup.skins.push_back({ .id = next + 1, .name = "red", .attachments = { setup.attachments[0].id }, .joints = { puppet.arm->documentId() } });
    setup.skins.push_back({ .id = next, .name = "blue" });
    setup.worn = next + 1;
    BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), setup).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    readsBack(scratch, *puppet.scene);
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &read).has_value());
    BOOST_CHECK(v3d::editor::scene::item::as<flat::Figure>(read.items().front())->setup() == setup);

    BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), plain).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *puppet.scene).has_value());
    alter(scratch, "UPDATE skins SET type_version = 1, payload = json_remove(payload, '$.joints', '$.worn')");
    readsBack(scratch, *puppet.scene);
}

/**
 * A figure's light switch is saved. A figure at version 2 has none, and is not lit.
 **/
BOOST_AUTO_TEST_CASE(store_saves_a_figures_light_switch) {
    const Scratch scratch("figure_lit");
    const Puppet puppet;
    puppet.figure->lit(true);
    BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *puppet.scene).has_value());
    const auto lit = [&scratch]() {
        v3d::editor::scene::Scene read;
        const auto done = boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &read);
        BOOST_REQUIRE_MESSAGE(done.has_value(), (done.has_value() ? std::string() : done.error().reason));
        return v3d::editor::scene::item::as<flat::Figure>(read.items().front())->lit();
    };
    BOOST_CHECK(lit());
    alter(scratch, "UPDATE items SET type_version = 2, payload = json_remove(payload, '$.lit') WHERE kind = 'figure'");
    BOOST_CHECK(!lit());
}

/**
 * A document of version 8 has no tables for figures, and reads as it did. Its first write adds them
 * and rewrites no row, and can save a figure.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_8_test) {
    const Scratch scratch("version_8");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *written).has_value());
    alter(scratch, std::string(DROP_FIGURES) + "PRAGMA user_version = 8");

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE_EQUAL(scene.count(), written->count());
    for (std::size_t index = 0; index < scene.count(); index++) {
        same(written->items()[index], scene.items()[index]);
    }
    BOOST_CHECK(scene.images().empty());
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 8);

    scene.add(boost::make_shared<flat::Figure>());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
    readsBack(scratch, scene);
}

/**
 * A document whose figure or image file is broken is refused, with a reason that says what is wrong
 * with it, and leaves the scene as it was.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_broken_figure_test) {
    const std::vector<std::pair<std::string, std::string>> broken{
        { "its light switch is not a boolean", "UPDATE items SET payload = json_set(payload, '$.lit', 1) WHERE kind = 'figure'" },
        { "is not in the figure", "UPDATE items SET parent = NULL WHERE name = 'arm'" },
        { "is not in the figure", "UPDATE slots SET joint = figure WHERE name = 'arm'" },
        { "slot 8 of item 1: its blend mode is not one of the four", "UPDATE slots SET payload = json_set(payload, '$.blend', 'overlay') WHERE name = 'arm'" },
        { "a colour of it is not", "UPDATE slots SET payload = json_set(payload, '$.colour', json('[1, 1, 1]'))" },
        { "a colour of it is not", "UPDATE slots SET payload = json_set(payload, '$.dark', 'black')" },
        { "what it shows is not text", "UPDATE slots SET payload = json_set(payload, '$.shows', 3)" },
        { "which no skin gives it", "UPDATE slots SET payload = json_set(payload, '$.shows', 'cape')" },
        { "slot", "UPDATE slots SET payload = json_set(payload, '$.depth', 1)" },
        { "written by a later build", "UPDATE slots SET type_version = 2" },
        { "no version this build can read", "UPDATE skins SET type_version = 0" },
        { "written by a later build", "UPDATE attachments SET type_version = 3" },
        { "two slots are named 'arm'", "UPDATE slots SET name = 'arm'" },
        { "its item is not a figure", "INSERT INTO skins SELECT 2, 500, 0, 'extra', 1, payload FROM skins" },
        { "its kind, hologram, is not one", "UPDATE attachments SET kind = 'hologram' WHERE name = 'fist'" },
        { "a number of it is not", "UPDATE attachments SET payload = json_set(payload, '$.size', 1)" },
        { "has no image, no size", "UPDATE attachments SET payload = json_set(payload, '$.size', json('[0, 1]'))" },
        { "not a list of ids", "UPDATE attachments SET payload = json_set(payload, '$.images', json('[1.5]'))" },
        { "not a list of ids", "UPDATE attachments SET payload = json_set(payload, '$.shown', -1)" },
        { "shows an image the document does not hold", "UPDATE attachments SET payload = json_set(payload, '$.images', json('[900]'), '$.shown', 0)" },
        { "shows an image the document does not hold", "DELETE FROM image_parts WHERE name = 'hand'" },
        { "no default skin", "DELETE FROM skins" },
        { "holds an attachment the figure does not have", "UPDATE skins SET payload = json_set(payload, '$.attachments', json('[900]'))" },
        { "its attachments are not a list", "UPDATE skins SET payload = json_set(payload, '$.attachments', 'all')" },
        { "its joints are not a list of ids", "UPDATE skins SET payload = json_set(payload, '$.joints', 3)" },
        { "whether it is worn is not a boolean", "UPDATE skins SET payload = json_set(payload, '$.worn', 1)" },
        { "owns a joint that is not in the figure", "UPDATE skins SET payload = json_set(payload, '$.joints', json('[900]'))" },
        { "the figure wears another skin", "UPDATE skins SET payload = json_set(payload, '$.worn', json('true')); "
            "INSERT INTO skins SELECT figure, 900, 1, 'extra', 2, payload FROM skins" },
        { "written by a later build", "UPDATE skins SET type_version = 3" },
        { "two attachments named 'wave'", "UPDATE attachments SET name = 'wave' WHERE name = 'fist'" },
        { "an id the document has not given", "UPDATE skins SET id = 900" },
        { "the id of something else", "UPDATE skins SET id = 1" },
        { "is not a UUID in lower case", "UPDATE image_parts SET image = 'atlas'; UPDATE images SET id = 'atlas'" },
        { "its size or its pixels", "UPDATE images SET payload = json_set(payload, '$.size', json('[64.5, 32]'))" },
        { "its pixels to a unit are not above zero", "UPDATE images SET payload = json_set(payload, '$.pixels_per_unit', 0)" },
        { "it names no file", "UPDATE images SET payload = json_set(payload, '$.path', '')" },
        { "is not within the image", "UPDATE images SET payload = json_set(payload, '$.size', json('[8, 8]'))" },
        { "its area is not four whole numbers", "UPDATE image_parts SET payload = json_set(payload, '$.area', json('[1, 2, 3]'))" },
        { "not one the document has given", "UPDATE image_parts SET id = 900 WHERE name = 'whole'" },
        { "written by a later build", "UPDATE images SET type_version = 2" },
        { "written by a later build", "UPDATE image_parts SET type_version = 3" },
    };
    for (const auto& [reason, sql] : broken) {
        BOOST_TEST_CONTEXT(sql) {
            const Scratch scratch("figure_broken");
            const Puppet puppet;
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *puppet.scene).has_value());
            // the tables would refuse some of these, so their references are not checked
            alter(scratch, "PRAGMA foreign_keys = OFF; " + sql);
            v3d::editor::scene::Scene kept;
            kept.add(boost::make_shared<flat::Figure>());
            const std::expected<void, v3d::type::Failure> read = boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &kept);
            BOOST_REQUIRE(!read.has_value());
            BOOST_CHECK_MESSAGE(read.error().reason.find(reason) != std::string::npos, read.error().reason);
            BOOST_CHECK_EQUAL(kept.count(), 1U);
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
