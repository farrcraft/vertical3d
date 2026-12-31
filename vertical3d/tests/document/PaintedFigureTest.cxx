/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Look.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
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
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::test::look;

/**
 * A document whose project holds painted.psd, in a directory that is removed before and after the
 * case.
 **/
struct Desk {
    Desk() : project(boost::filesystem::temp_directory_path() / "v3d_document_painted_figure") {
        boost::filesystem::remove_all(project);
        boost::filesystem::create_directories(project);
        for (const char* const name : { "painted.psd", "tagged.psd", "figure.psd", "zip_short.psd" }) {
            boost::filesystem::copy_file(boost::filesystem::path(V3D_PAINTED_DATA) / name, project / name);
        }
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void make(const std::string& file = "painted.psd", const std::string& name = "", std::optional<float> pixels = std::nullopt) const {
        const Outcome made = document->createFigureFrom(file, name, pixels);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    }

    /**
     * Why a figure is refused, which changes nothing.
     **/
    std::string refused(const std::string& file, std::optional<float> pixels = std::nullopt) const {
        const std::string before = look(*document->scene());
        const Outcome made = document->createFigureFrom(file, "", pixels);
        BOOST_CHECK_EQUAL(look(*document->scene()), before);
        return made ? std::string() : made.error().reason;
    }

    boost::shared_ptr<flat::Figure> figure(const std::string& name) const {
        const boost::shared_ptr<flat::Figure> found = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no figure");
        return found;
    }

    const image::File& record() const {
        BOOST_REQUIRE_EQUAL(document->scene()->images().size(), 1U);
        return *document->scene()->images().front();
    }

    /** How many PNGs the project has. **/
    std::size_t kept() const {
        const boost::filesystem::path folder = project / "assets" / "layers";
        return boost::filesystem::exists(folder) ? static_cast<std::size_t>(std::distance(boost::filesystem::directory_iterator(folder), {})) : 0U;
    }

    boost::filesystem::path project;
    boost::shared_ptr<Document> document;
};

const flat::Slot& slotOf(const flat::Setup& setup, const std::string& name) {
    for (const flat::Slot& slot : setup.slots) {
        if (slot.name == name) {
            return slot;
        }
    }
    throw std::runtime_error("there is no slot " + name);
}

const flat::Region& regionOf(const flat::Setup& setup, const std::string& name) {
    const std::int64_t slot = slotOf(setup, name).id;
    for (const flat::Attachment& attachment : setup.attachments) {
        if (attachment.slot == slot) {
            BOOST_CHECK_EQUAL(attachment.name, name);
            return std::get<flat::Region>(attachment.shape);
        }
    }
    throw std::runtime_error("the slot " + name + " has no region");
}

image::Layer layerOf(const image::Part& part) {
    BOOST_REQUIRE_MESSAGE(part.layer.has_value(), part.name << " is no layer");
    return part.layer.value_or(image::Layer());
}

bool near(const glm::vec2& one, const glm::vec2& two) {
    return std::abs(one.x - two.x) < 1e-5F && std::abs(one.y - two.y) < 1e-5F;
}

BOOST_AUTO_TEST_SUITE(document_painted_figure_test)

/**
 * Each layer has a slot on one joint, in the painting's order, and a region at the layer's place
 * and of its size. A hidden layer, and one in a hidden group, has a slot that shows nothing. The
 * opacity is with that of the group, and the blend mode is the slot's.
 **/
BOOST_FIXTURE_TEST_CASE(each_layer_has_a_slot_at_its_place, Desk) {
    make();
    const boost::shared_ptr<flat::Figure> made = figure("painted");
    BOOST_CHECK(made->selected());
    const std::vector<boost::shared_ptr<v3d::editor::scene::item::Item>> beneath = document->scene()->children(made->id());
    BOOST_REQUIRE_EQUAL(beneath.size(), 1U);
    const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(beneath.front());
    BOOST_REQUIRE(joint);
    BOOST_CHECK_EQUAL(joint->rigName(), "root");

    const flat::Setup& setup = made->setup();
    std::vector<std::string> names;
    std::string shown;
    for (const flat::Slot& slot : setup.slots) {
        names.push_back(slot.name);
        shown += slot.shows.empty() ? "-" : "+";
        BOOST_CHECK_EQUAL(slot.joint, joint->documentId());
        BOOST_CHECK_EQUAL(slot.colour.a, 1.0F);
    }
    BOOST_TEST(names == (std::vector<std::string>{ "Background", "Torso", "Shade", "Glow", "Spark", "Arm", "Hat", "Mouth" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(shown, "++++++--");
    BOOST_CHECK(slotOf(setup, "Shade").blend == flat::Blend::Multiply);
    BOOST_CHECK(slotOf(setup, "Glow").blend == flat::Blend::Screen);
    BOOST_CHECK(slotOf(setup, "Spark").blend == flat::Blend::Additive);
    BOOST_CHECK(slotOf(setup, "Arm").blend == flat::Blend::Normal);

    // the canvas is 48 pixels a side, with its middle at the joint and 100 pixels to a unit
    BOOST_CHECK(near(regionOf(setup, "Background").translation, glm::vec2(0.0F)));
    BOOST_CHECK(near(regionOf(setup, "Background").size, glm::vec2(0.48F)));
    BOOST_CHECK(near(regionOf(setup, "Torso").translation, glm::vec2(-0.18F, 0.08F)));
    BOOST_CHECK(near(regionOf(setup, "Torso").size, glm::vec2(0.24F, 0.16F)));
    BOOST_CHECK(near(regionOf(setup, "Spark").translation, glm::vec2(0.14F, -0.215F)));
    BOOST_CHECK_SMALL(regionOf(setup, "Torso").colour.a - (128.0F / 255.0F * 204.0F / 255.0F), 1e-5F);
    BOOST_CHECK_EQUAL(regionOf(setup, "Arm").colour.a, 1.0F);
}

/**
 * The file has one record, whose parts are its layers. Each names a PNG of the project with the
 * layer's pixels, and two layers that are alike share one.
 **/
BOOST_FIXTURE_TEST_CASE(each_part_names_the_png_of_its_layer, Desk) {
    make("painted.psd", "Cat", 12.0F);
    const image::File& held = record();
    BOOST_CHECK_EQUAL(held.name, "painted");
    BOOST_CHECK_EQUAL(held.path, "painted.psd");
    BOOST_CHECK(held.size == glm::uvec2(48U));
    BOOST_CHECK_EQUAL(held.pixelsPerUnit, 12.0F);
    BOOST_REQUIRE_EQUAL(held.parts.size(), 8U);
    const image::Part& torso = held.parts[1];
    BOOST_CHECK_EQUAL(torso.name, "Torso");
    const image::Layer layer = layerOf(torso);
    BOOST_CHECK(layer.id == 2U);
    BOOST_CHECK_EQUAL(layer.name, "Torso");
    BOOST_CHECK(layer.frame == (image::Frame{ .corner = glm::ivec2(-6, 8), .size = glm::uvec2(24U, 16U) }));
    BOOST_CHECK(!layer.missing);
    BOOST_CHECK(near(regionOf(figure("Cat")->setup(), "Torso").size, glm::vec2(2.0F, 16.0F / 12.0F)));
    // the hidden layers are both one magenta all over
    BOOST_CHECK_EQUAL(layerOf(held.parts[6]).image, layerOf(held.parts[7]).image);
    BOOST_CHECK_EQUAL(kept(), 7U);

    const v3d::image::Decoded png = v3d::image::Factory().read((project / layer.image).string());
    BOOST_REQUIRE(png.has_value());
    BOOST_CHECK_EQUAL((*png)->width(), 24U);
    BOOST_CHECK_EQUAL((*png)->height(), 16U);
    const unsigned char* const texel = (*png)->data();
    BOOST_CHECK(texel[0] == 230U && texel[1] == 140U && texel[2] == 80U && texel[3] == 255U);
}

/**
 * The figure is one change, and an undo and a redo go over it. It is there once the project is
 * saved and read again. The PNGs stay for the redo.
 **/
BOOST_FIXTURE_TEST_CASE(a_painted_figure_is_one_change, Desk) {
    make();
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
    const std::string once = look(*document->scene());
    const image::File before = record();
    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK(document->scene()->images().empty());
    BOOST_CHECK_EQUAL(kept(), 7U);
    std::ignore = document->redo();
    BOOST_CHECK_EQUAL(look(*document->scene()), once);
    BOOST_CHECK(record() == before);

    BOOST_REQUIRE(document->save().has_value());
    BOOST_CHECK_EQUAL(kept(), 7U);
    Document again(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(again.open(project / "project.json").has_value());
    BOOST_CHECK_EQUAL(look(*again.scene()), once);
}

/**
 * A file has one record, so its layers make one figure. Once nothing shows them they are replaced
 * in the record, which keeps its name, its pixels to a unit and its other parts, and an undo puts
 * the old ones back.
 **/
BOOST_FIXTURE_TEST_CASE(layers_that_are_shown_are_not_replaced, Desk) {
    make("painted.psd", "Cat", 12.0F);
    BOOST_CHECK_EQUAL(refused("painted.psd"), "figure from psd: Cat shows the layers of painted.psd already");
    BOOST_REQUIRE(document->remove({ figure("Cat") }).has_value());
    image::File file = record();
    file.name = "cat";
    file.parts.push_back({ .id = document->scene()->nextDocumentId(), .name = "whole" });
    document->scene()->nextDocumentId(file.parts.back().id + 1);
    BOOST_REQUIRE(document->scene()->replace(file).has_value());

    make();
    const image::File made = record();
    BOOST_CHECK(made.id == file.id);
    BOOST_CHECK_EQUAL(made.name, "cat");
    BOOST_CHECK_EQUAL(made.pixelsPerUnit, 12.0F);
    BOOST_REQUIRE_EQUAL(made.parts.size(), 9U);
    BOOST_CHECK_EQUAL(made.parts.front().name, "whole");
    BOOST_CHECK_GT(made.parts.back().id, file.parts.back().id);
    BOOST_CHECK(near(regionOf(figure("painted")->setup(), "Background").size, glm::vec2(4.0F)));
    std::ignore = document->undo();
    BOOST_CHECK(record() == file);
}

/**
 * Layers that share a name have slots and parts with a number, and one with no pixels has none.
 **/
BOOST_FIXTURE_TEST_CASE(what_holds_no_paint_has_no_slot, Desk) {
    make("figure.psd");
    std::vector<std::string> names;
    for (const flat::Slot& slot : figure("figure")->setup().slots) {
        names.push_back(slot.name);
    }
    const std::vector<std::string> first(names.begin(), names.begin() + 6);
    BOOST_TEST(first == (std::vector<std::string>{ "Background", "Arm", "\u0152il \u76ee \U0001D11E", "Shine", "Plain", "Old" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(names.size(), 8U);
    BOOST_CHECK_EQUAL(record().parts.size(), 8U);
}

/**
 * The tags of a file give its figure skins, a slot with several regions and a mesh, and leave a
 * group out. The figure wears the skin the file shows, through an undo, a redo and a save. The
 * parts have the names without the tags, and their layers the whole names.
 **/
BOOST_FIXTURE_TEST_CASE(the_tags_of_a_file_shape_its_figure, Desk) {
    make("tagged.psd");
    const boost::shared_ptr<flat::Figure> made = figure("tagged");
    const flat::Setup& setup = made->setup();
    std::vector<std::string> slots;
    for (const flat::Slot& slot : setup.slots) {
        std::string line = slot.name + ": " + slot.shows + " of";
        for (const flat::Attachment& each : setup.attachments) {
            line += each.slot == slot.id ? " " + each.name : std::string();
        }
        slots.push_back(line);
    }
    BOOST_TEST(slots == (std::vector<std::string>{ "Background: Background of Background", "Coat: Coat of Coat", "Cape: Cape of Cape", "torso: Shirt of Shirt Shirt",
        "Hat: Hat of Hat", "Mouth: Closed of Closed Open" }), boost::test_tools::per_element());
    std::vector<std::string> skins;
    skins.reserve(setup.skins.size());
    for (const flat::Skin& skin : setup.skins) {
        skins.push_back(skin.name + " " + std::to_string(skin.attachments.size()));
    }
    BOOST_TEST(skins == (std::vector<std::string>{ "default 4", "Blue 2", "red 2" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(setup.shown().name, "red");
    BOOST_CHECK_EQUAL(setup.attachments[1].kind(), "mesh");
    BOOST_REQUIRE_EQUAL(record().parts.size(), 8U);
    BOOST_CHECK_EQUAL(record().parts[2].name, "Shirt");
    BOOST_CHECK_EQUAL(layerOf(record().parts[2]).name, "Shirt [slot:torso]");

    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    std::ignore = document->redo();
    BOOST_CHECK_EQUAL(figure("tagged")->setup().shown().name, "red");
    BOOST_REQUIRE(document->save().has_value());
    Document again(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(again.open(project / "project.json").has_value());
    BOOST_CHECK_EQUAL(look(*again.scene()), look(*document->scene()));
}

/**
 * A file that cannot be used is refused, and says why.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_that_cannot_be_used_is_refused, Desk) {
    BOOST_CHECK_EQUAL(refused(""), "figure from psd: a file is given");
    BOOST_CHECK(refused("none.psd").starts_with("figure from psd: "));
    BOOST_CHECK(refused("zip_short.psd").starts_with("figure from psd: "));
    BOOST_CHECK_EQUAL(refused("painted.psd", 0.0F), "figure from psd: painted.psd cannot be used: its pixels to a unit are not above zero");
    BOOST_CHECK_EQUAL(kept(), 0U);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
