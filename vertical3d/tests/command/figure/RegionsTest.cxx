/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Picture.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::look;

/**
 * A puppet whose regions are changed, in a project that is never written.
 **/
struct Changing : v3d::editor::test::Puppet {
    figure::Change::Subject subject(const std::string& slot, const std::string& region) const {
        return { .scene = scene, .figure = figure, .slot = slot, .region = region };
    }

    void run(const figure::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::string before = look(*scene);
        (*made)->redo();
        const std::string after = look(*scene);
        (*made)->undo();
        BOOST_CHECK_EQUAL(look(*scene), before);
        (*made)->redo();
        BOOST_CHECK_EQUAL(look(*scene), after);
    }

    static std::string refused(const figure::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    /**
     * An attachment of the figure by its name.
     **/
    const flat::Attachment& named(const std::string& name) const {
        for (const flat::Attachment& each : figure->setup().attachments) {
            if (each.name == name) {
                return each;
            }
        }
        throw std::runtime_error("no attachment " + name);
    }

    const flat::Region& region(const std::string& name) const {
        return std::get<flat::Region>(named(name).shape);
    }

    boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_regions";
    boost::shared_ptr<const v3d::editor::store::Project> project =
        boost::make_shared<v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), directory);
};

BOOST_AUTO_TEST_SUITE(figure_regions_command_test)

/**
 * Each picture gets a slot and a region in the order given, sized by its pixels. A picture the
 * scene has an image file for uses it, and one given twice has one image file.
 **/
BOOST_FIXTURE_TEST_CASE(pictures_become_slots_and_regions, Changing) {
    const figure::Picture hat{ .file = directory / "parts" / "hat.png", .size = glm::uvec2(300U, 50U) };
    const figure::Picture sheet{ .file = directory / "assets" / "atlas.png", .size = glm::uvec2(64U, 32U) };
    run(figure::addImages(subject("", ""), project, body, { hat, sheet, hat }));
    const flat::Setup& setup = figure->setup();
    BOOST_REQUIRE_EQUAL(setup.slots.size(), 5U);
    BOOST_CHECK_EQUAL(setup.slots[2].name, "hat");
    BOOST_CHECK_EQUAL(setup.slots[2].shows, "hat");
    BOOST_CHECK_EQUAL(setup.slots[2].joint, body->documentId());
    BOOST_CHECK_EQUAL(setup.slots[3].name, "atlas");
    BOOST_CHECK_EQUAL(setup.slots[4].name, "hat.001");
    BOOST_CHECK(region("hat").size == glm::vec2(3.0F, 0.5F));
    BOOST_REQUIRE_EQUAL(scene->images().size(), 2U);
    BOOST_CHECK_EQUAL(scene->images().back()->path, "parts/hat.png");
    BOOST_CHECK(region("atlas").images == std::vector<std::int64_t>{ atlas->parts[0].id });
    BOOST_CHECK(region("atlas").size == glm::vec2(64.0F, 32.0F) / 50.0F);
    BOOST_CHECK_EQUAL(refused(figure::addImages(subject("", ""), project, body, {})), "add images: image files are given, and there were none");
}

/**
 * A picture that shrank below a rectangle its image file names is refused, and nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_picture_too_small_for_its_parts_is_refused, Changing) {
    const std::string before = look(*scene);
    const figure::Picture small{ .file = directory / "assets" / "atlas.png", .size = glm::uvec2(16U, 16U) };
    BOOST_CHECK(refused(figure::addImages(subject("", ""), project, body, { small })).starts_with("add images: atlas.png cannot be used: "));
    BOOST_CHECK_EQUAL(look(*scene), before);
}

/**
 * A region is added to the default skin with a name of its own. A slot shows it when it showed
 * nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_added_and_removed, Changing) {
    const std::vector<figure::Picture> blink{ { .file = directory / "a.png", .size = glm::uvec2(100U) }, { .file = directory / "b.png", .size = glm::uvec2(50U) } };
    run(figure::addRegion(subject("arm", ""), project, blink, "wave"));
    BOOST_CHECK_EQUAL(figure->setup().slots.front().shows, "wave");
    BOOST_CHECK_EQUAL(region("wave.001").images.size(), 2U);
    BOOST_CHECK(region("wave.001").size == glm::vec2(1.0F));
    BOOST_CHECK_EQUAL(figure->setup().skins.front().attachments.size(), 4U);

    run(figure::removeRegion(subject("arm", "wave")));
    BOOST_CHECK(figure->setup().slots.front().shows.empty());
    run(figure::addRegion(subject("arm", ""), project, blink, ""));
    BOOST_CHECK_EQUAL(figure->setup().slots.front().shows, "a");
    BOOST_CHECK_EQUAL(refused(figure::removeRegion(subject("arm", "wave"))), "remove region: the slot arm has no region called wave");
}

/**
 * A slot goes on showing a region that is renamed. It keeps the old name when another skin gives it
 * a region of that name.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_renamed, Changing) {
    run(figure::renameRegion(subject("arm", "wave"), "fist"));
    BOOST_CHECK_EQUAL(figure->setup().slots.front().shows, "fist.001");
    BOOST_CHECK_EQUAL(refused(figure::renameRegion(subject("arm", "fist"), "")), "rename region: a name is given");

    flat::Setup setup = figure->setup();
    flat::Attachment steel = named("fist.001");
    steel.id = scene->nextDocumentId();
    setup.attachments.push_back(steel);
    setup.skins.push_back({ .id = steel.id + 1, .name = "armour", .attachments = { steel.id } });
    scene->nextDocumentId(steel.id + 2);
    BOOST_REQUIRE(scene->setup(figure->id(), setup).has_value());
    run(figure::renameRegion(subject("arm", "fist.001"), "open"));
    BOOST_CHECK_EQUAL(figure->setup().slots.front().shows, "fist.001");
}

/**
 * A region's placement takes the numbers given and keeps the others, and its colour is its own.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_placed_and_coloured, Changing) {
    run(figure::placeRegion(subject("arm", "wave"), { .translation = glm::vec2(4.0F, 5.0F), .size = glm::vec2(2.0F) }));
    BOOST_CHECK(region("wave").translation == glm::vec2(4.0F, 5.0F));
    BOOST_CHECK_EQUAL(region("wave").rotation, 400.0F);
    BOOST_CHECK(region("wave").scale == glm::vec2(1.0F, -2.0F));
    BOOST_CHECK(region("wave").size == glm::vec2(2.0F));
    run(figure::placeRegion(subject("arm", "wave"), { .rotation = 10.0F, .scale = glm::vec2(3.0F) }));
    BOOST_CHECK_EQUAL(region("wave").rotation, 10.0F);
    BOOST_CHECK(region("wave").scale == glm::vec2(3.0F));
    run(figure::colourRegion(subject("arm", "wave"), glm::vec4(0.25F)));
    BOOST_CHECK(region("wave").colour == glm::vec4(0.25F));
}

/**
 * A region takes other pictures and shows the first, or another of those it has. It takes a
 * picture's size only when it is asked to, and a file read again brings its new size.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_shows_other_pictures, Changing) {
    run(figure::showImages(subject("arm", "wave"), project, { .shown = 0 }));
    BOOST_CHECK_EQUAL(region("wave").shown, 0U);
    BOOST_CHECK(region("wave").size == glm::vec2(0.7F, 0.2F));
    BOOST_CHECK_EQUAL(refused(figure::showImages(subject("arm", "wave"), project, { .shown = 2 })),
        "region images: wave shows 2 images, and the first is at place 0");

    run(figure::showImages(subject("arm", "wave"), project,
        { .pictures = { { .file = directory / "a.png", .size = glm::uvec2(100U) }, { .file = directory / "b.png", .size = glm::uvec2(50U, 200U) } }, .shown = 1, .resize = true }));
    BOOST_CHECK(region("wave").size == glm::vec2(0.5F, 2.0F));
    run(figure::showImages(subject("arm", "wave"), project, { .resize = true, .reread = { { .file = directory / "b.png", .size = glm::uvec2(300U, 100U) } } }));
    BOOST_CHECK(region("wave").size == glm::vec2(3.0F, 1.0F));
    BOOST_CHECK(scene->images().back()->size == glm::uvec2(300U, 100U));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
