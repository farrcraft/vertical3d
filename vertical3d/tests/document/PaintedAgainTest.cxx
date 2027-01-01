/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::test::look;

/**
 * A figure made from cat.psd, which is painted.psd until a case paints over it with repainted.psd.
 * The canvas has 48 pixels a side, and 12 make a unit.
 **/
struct Desk {
    Desk() : project(boost::filesystem::temp_directory_path() / "v3d_document_painted_again") {
        boost::filesystem::remove_all(project);
        boost::filesystem::create_directories(project);
        paint("painted.psd");
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
        BOOST_REQUIRE(document->createFigureFrom("cat.psd", "Cat", 12.0F).has_value());
        cat = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Cat"));
        BOOST_REQUIRE(cat);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void paint(const std::string& name) const {
        boost::filesystem::copy_file(boost::filesystem::path(V3D_PAINTED_DATA) / name, project / "cat.psd",
            boost::filesystem::copy_options::overwrite_existing);
    }

    Outcome again() const {
        return document->readAgain({ .scene = document->scene(), .project = document->project(), .image = "cat" });
    }

    v3d::editor::document::Done read() const {
        const Outcome made = again();
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        return *made;
    }

    const image::File& record() const {
        return *document->scene()->images().front();
    }

    image::Layer layerOf(const std::string& part) const {
        const auto found = std::ranges::find(record().parts, part, &image::Part::name);
        return found == record().parts.end() ? image::Layer() : found->layer.value_or(image::Layer());
    }

    /** The attachment of the slot of a name, which has one. **/
    const flat::Attachment& attachmentOf(const std::string& name) const {
        const flat::Setup& setup = cat->setup();
        const auto slot = std::ranges::find(setup.slots, name, &flat::Slot::name);
        if (slot == setup.slots.end()) {
            throw std::runtime_error("there is no slot " + name);
        }
        return *std::ranges::find(setup.attachments, slot->id, &flat::Attachment::slot);
    }

    void run(const figure::Change::Made& made) const {
        BOOST_REQUIRE(document->figure(made).has_value());
    }

    v3d::editor::command::image::Change::Subject part(const std::string& name) const {
        return { .scene = document->scene(), .project = document->project(), .image = "cat", .part = name };
    }

    /**
     * Do something that is one change of a name, whose undo and redo give what was before it and
     * after it.
     **/
    v3d::editor::document::Done one(const std::string& name, const std::function<Outcome()>& act) const {
        const std::string before = look(*document->scene());
        const image::File was = record();
        const Outcome made = act();
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::string after = look(*document->scene());
        const image::File is = record();
        BOOST_CHECK_EQUAL(document->history()->undo()->name(), name);
        BOOST_CHECK_EQUAL(look(*document->scene()), before);
        BOOST_CHECK(record() == was);
        document->history()->redo();
        BOOST_CHECK_EQUAL(look(*document->scene()), after);
        BOOST_CHECK(record() == is);
        return *made;
    }

    /** Read the file as it is now again, which finds every layer where the last change put it. **/
    void settled() const {
        BOOST_CHECK_EQUAL(read().message, "read image again: cat.psd is as it was");
    }

    std::string slots() const {
        std::string names;
        for (const flat::Slot& slot : cat->setup().slots) {
            names += (names.empty() ? "" : ", ") + slot.name;
        }
        return names;
    }

    boost::filesystem::path project;
    boost::shared_ptr<Document> document;
    boost::shared_ptr<flat::Figure> cat;
};

BOOST_AUTO_TEST_SUITE(document_painted_again_test)

/**
 * A figure is posed, keyed and has a region moved and one made a mesh. Its file is painted over,
 * and has a new layer, a renamed one and one that is gone. Read again, it keeps all that the artist
 * did, as one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_painted_over_keeps_the_rig, Desk) {
    const boost::shared_ptr<flat::Joint> root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->children(cat->id()).front());
    BOOST_REQUIRE(document->set({ root }, "rotation", 20.0F).has_value());
    BOOST_REQUIRE(document->key({ root }, 1).has_value());
    const figure::Change::Subject torso{ .scene = document->scene(), .figure = cat, .slot = "Torso", .region = "Torso" };
    run(figure::placeRegion(torso, { .translation = glm::vec2(1.0F, 2.0F) }));
    run(figure::makeMesh({ .scene = document->scene(), .figure = cat, .slot = "Glow", .region = "Glow" }, {}));
    run(figure::placeRegion({ .scene = document->scene(), .figure = cat, .slot = "Spark", .region = "Spark" }, { .rotation = 45.0F }));
    const std::vector<image::Part> parts = record().parts;
    const auto pose = root->pose();
    const auto curves = document->scene()->curves(root->id());
    BOOST_REQUIRE(!curves.empty());
    const flat::Region moved = std::get<flat::Region>(attachmentOf("Torso").shape);
    const flat::Attachment spark = attachmentOf("Spark");
    const flat::Attachment glow = attachmentOf("Glow");
    const std::string before = look(*document->scene());
    const std::size_t depth = document->history()->undoDepth();

    paint("repainted.psd");
    const v3d::editor::document::Done done = read();
    BOOST_CHECK_EQUAL(done.message, "read cat.psd again: 2 layers repainted, 1 renamed, 1 new, 1 missing - the console lists 3 things to know");
    BOOST_TEST(done.notes == (std::vector<std::string>{ "the layer Ember is taken for the layer Spark, by its pixels",
        "the layer Hat is missing. The part Hat keeps the picture it had", "the layer Scarf is new. Cat has it in the slot Scarf, on the joint root" }),
        boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_CHECK(root->pose() == pose);
    BOOST_CHECK(document->scene()->curves(root->id()) == curves);
    BOOST_CHECK(attachmentOf("Spark") == spark);
    BOOST_CHECK(attachmentOf("Glow") == glow);

    std::vector<std::string> slots;
    for (const flat::Slot& slot : cat->setup().slots) {
        slots.push_back(slot.name + (slot.shows.empty() ? " -" : ""));
    }
    BOOST_TEST(slots == (std::vector<std::string>{ "Background", "Torso", "Scarf", "Shade", "Glow", "Spark", "Arm", "Hat -", "Mouth -" }),
        boost::test_tools::per_element());
    // the frame grew by 4 pixels at the right, 2 at the top and 6 at the bottom
    BOOST_CHECK(layerOf("Torso").frame == (image::Frame{ .corner = glm::ivec2(-6, 6), .size = glm::uvec2(28U, 24U) }));
    const flat::Region& torsoNow = std::get<flat::Region>(attachmentOf("Torso").shape);
    BOOST_CHECK_LT(glm::distance(torsoNow.size, glm::vec2(28.0F, 24.0F) / 12.0F), 1e-5F);
    BOOST_CHECK_LT(glm::distance(torsoNow.translation, moved.translation + (glm::vec2(2.0F, -2.0F) / 12.0F)), 1e-5F);
    BOOST_CHECK_EQUAL(torsoNow.colour.a, moved.colour.a);
    // the scarf went along with the torso. Its middle is 3 pixels right of the old one, and 6 below
    BOOST_CHECK_LT(glm::distance(std::get<flat::Region>(attachmentOf("Scarf").shape).translation, moved.translation + (glm::vec2(3.0F, -6.0F) / 12.0F)), 1e-5F);

    BOOST_REQUIRE_EQUAL(record().parts.size(), parts.size() + 1);
    for (std::size_t each = 0; each < parts.size(); each++) {
        BOOST_CHECK_EQUAL(record().parts[each].id, parts[each].id);
        BOOST_CHECK_EQUAL(record().parts[each].name, parts[each].name);
    }
    BOOST_CHECK_EQUAL(layerOf("Spark").name, "Ember");
    BOOST_CHECK(layerOf("Spark").id == 7U);
    BOOST_CHECK(layerOf("Hat").missing);
    BOOST_CHECK(layerOf("Glow").frame == (image::Frame{ .corner = glm::ivec2(4, 28), .size = glm::uvec2(26U, 10U) }));

    const std::string after = look(*document->scene());
    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_CHECK(record().parts == parts);
    std::ignore = document->redo();
    BOOST_CHECK_EQUAL(look(*document->scene()), after);
    BOOST_REQUIRE(document->save().has_value());
    Document opened(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(opened.open(project / "project.json").has_value());
    BOOST_CHECK_EQUAL(look(*opened.scene()), after);
    BOOST_CHECK(*opened.scene()->images().front() == record());
}

/**
 * A mesh that is welded to another keeps its weld and its weights when the file is read again,
 * though the images of both grew.
 *
 * Passes before the change: a read moves no point, so the weights that were there still fit.
 **/
BOOST_FIXTURE_TEST_CASE(a_weld_is_closed_after_a_read, Desk) {
    const auto named = [this](const std::string& name) {
        return figure::Change::Subject{ .scene = document->scene(), .figure = cat, .slot = name, .region = name };
    };
    for (const std::string name : { "Torso", "Glow" }) {
        run(figure::makeMesh(named(name), {}));
        run(figure::bindRegion(named(name), {}));
    }
    run(figure::mesh::weld(named("Glow"), { .slot = "Torso", .region = "Torso" }, 50.0F));
    const flat::Mesh before = std::get<flat::Mesh>(attachmentOf("Glow").shape);
    BOOST_REQUIRE_EQUAL(before.welds.size(), 1U);
    paint("repainted.psd");
    one("read image again", [this]() { return again(); });
    const flat::Mesh& after = std::get<flat::Mesh>(attachmentOf("Glow").shape);
    BOOST_CHECK(after.welds == before.welds);
    BOOST_CHECK(after.binds == before.binds);
    for (v3d::brep::Index point = 0; point < before.geometry->vertexCount(); point++) {
        BOOST_CHECK_EQUAL(v3d::brep::weight::weightOf(*after.geometry, point, 0), v3d::brep::weight::weightOf(*before.geometry, point, 0));
    }
}

/**
 * A file that did not change is no change, before it is painted over and after.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_that_did_not_change_is_no_change, Desk) {
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(read().message, "read image again: cat.psd is as it was");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    paint("repainted.psd");
    BOOST_CHECK(read().undoable);
    const std::string once = look(*document->scene());
    const v3d::editor::document::Done twice = read();
    BOOST_CHECK(!twice.undoable);
    BOOST_CHECK(twice.notes.empty());
    BOOST_CHECK_EQUAL(look(*document->scene()), once);
}

/**
 * What cannot be read again is refused and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_read_again_is_refused, Desk) {
    const std::string before = look(*document->scene());
    const auto refused = [this]() {
        const Outcome made = again();
        return made ? std::string() : made.error().reason;
    };
    paint("zip_short.psd");
    BOOST_CHECK(refused().starts_with("read image again: "));
    boost::filesystem::remove(project / "cat.psd");
    BOOST_CHECK(refused().starts_with("read image again: "));
    BOOST_CHECK_EQUAL(document->readAgain({ .scene = document->scene(), .project = document->project(), .image = "dog" }).error().reason,
        "read image again: there is no image called dog");
    BOOST_CHECK_EQUAL(look(*document->scene()), before);

    image::File plain = record();
    plain.id = v3d::material::Id::make();
    plain.name = "plain";
    plain.path = "plain.png";
    plain.parts.clear();
    BOOST_REQUIRE(document->scene()->add(plain).has_value());
    BOOST_CHECK_EQUAL(document->readAgain({ .scene = document->scene(), .project = document->project(), .image = "plain" }).error().reason,
        "read image again: plain has no layers. The views read its file when it changes");
}

/**
 * A layer that arrived as new is the one that went missing. The part that went takes it, and what
 * the last read added for it goes. The part keeps its id, its name and its slot.
 **/
BOOST_FIXTURE_TEST_CASE(a_missing_part_takes_a_new_layer, Desk) {
    const std::int64_t hat = std::ranges::find(record().parts, "Hat", &image::Part::name)->id;
    const std::string before = slots();
    paint("repainted.psd");
    BOOST_REQUIRE(layerOf("Hat").name == "Hat");
    BOOST_REQUIRE(read().undoable);
    BOOST_REQUIRE(layerOf("Hat").missing);
    const image::Layer scarf = layerOf("Scarf");
    const v3d::editor::document::Done done = one("match layer", [this]() { return document->matchLayer(part("Hat"), "Scarf"); });
    BOOST_CHECK_EQUAL(done.message, "matched the part Hat with the layer Scarf of cat.psd: 1 layer repainted, 1 renamed - the console lists 1 thing to know");
    BOOST_REQUIRE_EQUAL(done.notes.size(), 1U);
    BOOST_CHECK_EQUAL(done.notes.front(), "the region Scarf is taken out of the slot Scarf, and the slot with it");
    BOOST_CHECK_EQUAL(slots(), before);
    BOOST_CHECK(std::ranges::find(record().parts, "Scarf", &image::Part::name) == record().parts.end());
    BOOST_CHECK_EQUAL(std::ranges::find(record().parts, "Hat", &image::Part::name)->id, hat);
    const image::Layer now = layerOf("Hat");
    BOOST_CHECK(!now.missing);
    BOOST_CHECK_EQUAL(now.name, "Scarf");
    BOOST_CHECK(now.id == scarf.id);
    BOOST_CHECK_EQUAL(attachmentOf("Hat").images().front(), hat);
    settled();
}

/**
 * A layer that was taken for a part is a new one. It gets a part and a slot, and the part it had is
 * missing. No later read gives the part the layer back.
 **/
BOOST_FIXTURE_TEST_CASE(a_layer_is_not_the_part_it_was_taken_for, Desk) {
    paint("repainted.psd");
    BOOST_REQUIRE(read().undoable);
    BOOST_REQUIRE_EQUAL(layerOf("Spark").name, "Ember");
    const flat::Attachment spark = attachmentOf("Spark");
    const v3d::editor::document::Done done = one("split layer", [this]() { return document->splitLayer(part("Spark")); });
    BOOST_CHECK_EQUAL(done.message, "made the layer Ember of cat.psd a part of its own: 1 new, 1 missing - the console lists 2 things to know");
    BOOST_CHECK(layerOf("Spark").missing);
    BOOST_CHECK_EQUAL(layerOf("Spark").name, "Spark");
    BOOST_CHECK(attachmentOf("Spark") == spark);
    BOOST_CHECK_EQUAL(layerOf("Ember").name, "Ember");
    BOOST_CHECK_EQUAL(attachmentOf("Ember").name, "Ember");
    settled();

    // the same is said before the file is read, when the part still has its picture and its name
    std::ignore = document->undo();
    std::ignore = document->undo();
    const image::Layer was = layerOf("Spark");
    one("split layer", [this]() { return document->splitLayer(part("Spark")); });
    BOOST_CHECK(layerOf("Spark").missing);
    BOOST_CHECK_EQUAL(layerOf("Spark").image, was.image);
    settled();
}

/**
 * Two parts whose layers are both in the file trade them, and nothing is missing.
 **/
BOOST_FIXTURE_TEST_CASE(two_parts_trade_their_layers, Desk) {
    const v3d::editor::document::Done done = one("match layer", [this]() { return document->matchLayer(part("Torso"), "Glow"); });
    BOOST_CHECK_EQUAL(done.message, "matched the part Torso with the layer Glow of cat.psd: 2 layers repainted, 2 renamed");
    BOOST_CHECK_EQUAL(layerOf("Torso").name, "Glow");
    BOOST_CHECK_EQUAL(layerOf("Glow").name, "Torso");
    BOOST_CHECK(!layerOf("Torso").missing && !layerOf("Glow").missing);
    settled();
}

/**
 * A part that the figure had from the start loses its layer to a missing one. It is marked missing
 * and is still shown, since the artist can have worked on it.
 **/
BOOST_FIXTURE_TEST_CASE(a_part_the_figure_had_is_kept, Desk) {
    paint("repainted.psd");
    BOOST_REQUIRE(read().undoable);
    const std::string before = slots();
    const flat::Attachment torso = attachmentOf("Torso");
    one("match layer", [this]() { return document->matchLayer(part("Hat"), "Torso"); });
    BOOST_CHECK_EQUAL(slots(), before);
    BOOST_CHECK(attachmentOf("Torso") == torso);
    BOOST_CHECK(layerOf("Torso").missing);
    BOOST_CHECK_EQUAL(layerOf("Torso").name, "Torso (replaced)");
    BOOST_CHECK_EQUAL(layerOf("Hat").name, "Torso");
    settled();
}

/**
 * What cannot be matched is refused and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_matched_is_refused, Desk) {
    paint("repainted.psd");
    BOOST_REQUIRE(read().undoable);
    const std::string before = look(*document->scene());
    BOOST_CHECK_EQUAL(document->matchLayer(part("Hat"), "Hat").error().reason, "match layer: the part Hat has its own layer already");
    BOOST_CHECK_EQUAL(document->matchLayer(part("Torso"), "Hat").error().reason, "match layer: the file has no layer for the part Hat");
    BOOST_CHECK_EQUAL(document->matchLayer(part("Torso"), "Boot").error().reason, "match layer: there is no part called Boot");
    BOOST_CHECK_EQUAL(document->splitLayer(part("Hat")).error().reason, "split layer: the file has no layer for the part Hat");
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
