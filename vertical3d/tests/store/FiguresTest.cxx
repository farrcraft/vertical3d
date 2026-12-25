/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scenes.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstddef>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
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
        { "written by a later build", "UPDATE attachments SET type_version = 2" },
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
        { "holds an attachment the figure does not have", "UPDATE skins SET payload = json('{\"attachments\": [900]}')" },
        { "its attachments are not a list", "UPDATE skins SET payload = json('{\"attachments\": \"all\"}')" },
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
