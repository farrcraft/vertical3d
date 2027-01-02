/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/log/Logger.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
namespace item = v3d::editor::scene::item;
using v3d::editor::document::Document;

const char* const EXAMPLE = "data/scripts/examples/robin.ts";

/**
 * The project a script of the robin example makes, read back.
 **/
struct Robin final {
    /**
     * @param name the project's directory, which no other case has
     * @param last the start of the first line to leave out, or empty to run the whole example
     **/
    explicit Robin(const std::string& name, const std::string& last = "") : scratch(name) {
        boost::filesystem::create_directories(scratch.project());
        boost::filesystem::copy("data/scripts/examples/robin", scratch.project() / "robin", boost::filesystem::copy_options::recursive);
        std::ifstream stream(EXAMPLE, std::ios::binary);
        std::string source{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
        if (!last.empty()) {
            const std::size_t end = source.find("\n" + last);
            BOOST_REQUIRE_NE(end, std::string::npos);
            source = source.substr(0, end) + "\nproject.save();\n";
        }
        const v3d::editor::headless::Ran ran = v3d::editor::headless::headlessHere(scratch.script(source), scratch.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        printed = ran.printed;
        document = v3d::editor::headless::saved(scratch.project());
        figure = item::as<flat::Figure>(document->scene()->named("Robin"));
        BOOST_REQUIRE(figure);
        BOOST_REQUIRE_EQUAL(document->scene()->images().size(), 1U);
    }

    const flat::Slot& slot(const std::string& name) const {
        const std::vector<flat::Slot>& slots = figure->setup().slots;
        const auto found = std::ranges::find(slots, name, &flat::Slot::name);
        BOOST_REQUIRE_MESSAGE(found != slots.end(), name);
        return *found;
    }

    /** What the slot of a name shows. **/
    const flat::Attachment& shown(const std::string& name) const {
        const flat::Slot& on = slot(name);
        const std::vector<flat::Attachment>& all = figure->setup().attachments;
        const auto found = std::ranges::find_if(all, [&on](const flat::Attachment& each) { return each.slot == on.id && each.name == on.shows; });
        BOOST_REQUIRE_MESSAGE(found != all.end(), name);
        return *found;
    }

    const image::Part& part(const std::string& name) const {
        const std::vector<image::Part>& parts = document->scene()->images().front()->parts;
        const auto found = std::ranges::find(parts, name, &image::Part::name);
        BOOST_REQUIRE_MESSAGE(found != parts.end(), name);
        return *found;
    }

    boost::shared_ptr<flat::Joint> joint(const std::string& name) const {
        const boost::shared_ptr<flat::Joint> found = item::as<flat::Joint>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, name);
        return found;
    }

    std::vector<std::string> slots() const {
        std::vector<std::string> names;
        for (const flat::Slot& each : figure->setup().slots) {
            names.push_back(each.name);
        }
        return names;
    }

    v3d::editor::headless::Scratch scratch;
    std::string printed;
    boost::shared_ptr<Document> document;
    boost::shared_ptr<flat::Figure> figure;
};

BOOST_AUTO_TEST_SUITE(robin_files_test)

/**
 * The example reads its painting again after an artist gave it a new layer, renamed one, took one
 * out and painted over another. The poses, the keys, the places of the parts and the ids are what
 * they were just before.
 **/
BOOST_AUTO_TEST_CASE(a_painting_read_again_keeps_the_robin) {
    const Robin before("robin_before", "image.path(");
    const Robin after("robin_after");
    BOOST_TEST(before.slots() == (std::vector<std::string>{ "Branch", "Leaf", "Tail", "Legs", "Trunk", "Breast", "Shade", "Wing", "Skull", "Beak", "Eye" }),
        boost::test_tools::per_element());
    BOOST_TEST(after.slots() == (std::vector<std::string>{ "Branch", "Tail", "Legs", "Trunk", "Breast", "Shade", "Wing", "Skull", "Beak", "Eye", "Berry" }),
        boost::test_tools::per_element());
    BOOST_CHECK_NE(after.printed.find("1 layer repainted, 1 renamed, 1 new, 1 missing"), std::string::npos);

    for (const char* const name : { "root", "Hips", "Rump", "Neck", "Shoulder" }) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_CHECK(after.joint(name)->pose() == before.joint(name)->pose());
            BOOST_CHECK(after.document->scene()->curves(after.joint(name)->id()) == before.document->scene()->curves(before.joint(name)->id()));
        }
    }
    BOOST_CHECK_EQUAL(after.document->scene()->curves(after.joint("Shoulder")->id()).at("rotation").keys().size(), 4U);
    for (const char* const name : { "Branch", "Tail", "Legs", "Trunk", "Breast", "Shade", "Skull", "Beak", "Eye" }) {
        BOOST_TEST_CONTEXT(name) {
            BOOST_CHECK(after.slot(name) == before.slot(name));
            BOOST_CHECK(after.shown(name) == before.shown(name));
        }
    }
    for (const char* const name : { "Tail", "Wing" }) {
        BOOST_CHECK_EQUAL(after.part(name).id, before.part(name).id);
        BOOST_CHECK(!after.part(name).layer.value_or(image::Layer()).image.empty());
    }
    BOOST_CHECK_EQUAL(after.part("Tail").layer.value_or(image::Layer()).name, "Tail feathers");

    // the berry goes where the beak and the eye go
    BOOST_CHECK_EQUAL(after.slot("Berry").joint, after.slot("Beak").joint);
    BOOST_CHECK_EQUAL(after.slot("Berry").joint, after.joint("Neck")->documentId());
    const auto* const wing = std::get_if<flat::Mesh>(&after.shown("Wing").shape);
    BOOST_REQUIRE(wing);
    BOOST_CHECK_EQUAL(wing->binds.size(), 1U);
}

/**
 * The example's glTF export is a rig that a game loads, with a slot for each part and the keys as
 * one clip.
 **/
BOOST_AUTO_TEST_CASE(a_game_loads_the_robin) {
    const Robin made("robin_game");
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager(made.scratch.project().string(), logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = manager.load<v3d::asset::media::kind::Rig>("robin.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    BOOST_REQUIRE_EQUAL(loaded->figures().size(), 1U);
    BOOST_CHECK_EQUAL(loaded->figures().front().rig->slots.size(), 11U);
    BOOST_CHECK_EQUAL(loaded->figures().front().clips.size(), 1U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
