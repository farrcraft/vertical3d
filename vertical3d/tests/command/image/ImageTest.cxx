/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/image/Files.h>
#include <vertical3d/src/command/image/Parts.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace command = v3d::editor::command::image;
namespace image = v3d::editor::scene::image;

/**
 * A puppet whose atlas is changed, in a project that is never written. Its scene has a second image
 * file, which nothing shows, called "hat".
 **/
struct Changing : v3d::editor::test::Puppet {
    Changing() :
        directory(boost::filesystem::temp_directory_path() / "v3d_image_changes"),
        project(boost::make_shared<v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), directory)) {
        BOOST_REQUIRE(scene->add(image::File{ .id = {}, .name = "hat", .path = "assets/hat.png", .parts = { { .name = "hat" } } }).has_value());
    }

    command::Change::Subject of(const std::string& name, const std::string& part = "") const {
        return { .scene = scene, .project = project, .image = name, .part = part };
    }

    /**
     * Every image file as the scene holds it.
     **/
    std::vector<image::File> held() const {
        std::vector<image::File> files;
        for (const boost::shared_ptr<const image::File>& each : scene->images()) {
            files.push_back(*each);
        }
        return files;
    }

    /**
     * Do a change, and check that its undo and its redo give the whole of every record back.
     **/
    void run(const command::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_CHECK(!(*made)->empty());
        const std::vector<image::File> before = held();
        (*made)->redo();
        const std::vector<image::File> after = held();
        BOOST_CHECK(after != before);
        (*made)->undo();
        BOOST_CHECK(held() == before);
        (*made)->redo();
        BOOST_CHECK(held() == after);
    }

    static std::string refused(const command::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    /**
     * The atlas as the scene holds it now.
     **/
    const image::File& now() const {
        return *scene->image(atlas->id);
    }

    boost::filesystem::path directory;
    boost::shared_ptr<v3d::editor::store::Project> project;
};

BOOST_AUTO_TEST_SUITE(command_image_test)

/**
 * A record keeps its id, its parts and what shows it through each change to it.
 **/
BOOST_FIXTURE_TEST_CASE(a_record_is_renamed_moved_and_scaled, Changing) {
    run(command::rename(of("atlas"), "sheet"));
    BOOST_CHECK_EQUAL(now().name, "sheet");
    run(command::rename(of("sheet"), "hat"));
    BOOST_CHECK_EQUAL(now().name, "hat.001");
    run(command::rename(of("hat.001"), "atlas"));

    run(command::moveTo(of("atlas"), { .file = directory / "assets" / "large.png", .size = glm::uvec2(128U, 64U) }));
    BOOST_CHECK_EQUAL(now().path, "assets/large.png");
    BOOST_CHECK(now().size == glm::uvec2(128U, 64U));
    const boost::filesystem::path outside = directory.parent_path() / "v3d_other" / "large.png";
    run(command::moveTo(of("atlas"), { .file = outside, .size = glm::uvec2(128U, 64U) }));
    BOOST_CHECK_EQUAL(now().path, outside.generic_string());

    run(command::scale(of("atlas"), 25.0F));
    BOOST_CHECK_EQUAL(now().pixelsPerUnit, 25.0F);
    BOOST_CHECK(now().parts == atlas->parts);
    BOOST_CHECK_EQUAL(scene->showing(atlas->parts[1].id).size(), 1U);
}

/**
 * What a record already is makes a change that changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_to_what_is_there_is_empty, Changing) {
    const std::vector<command::Change::Made> same{ command::rename(of("atlas"), "atlas"), command::scale(of("atlas"), 50.0F),
        command::moveTo(of("atlas"), { .file = directory / "assets" / "other" / ".." / "atlas.png", .size = atlas->size }),
        command::setParts(of("atlas"), atlas->parts) };
    for (const command::Change::Made& made : same) {
        BOOST_REQUIRE(made.has_value());
        BOOST_CHECK((*made)->empty());
        BOOST_CHECK((*made)->said().ends_with(": everything is as it was asked to be already"));
    }
}

/**
 * A new part takes an id of its own, which it has again after an undo, and a name no other part
 * has.
 **/
BOOST_FIXTURE_TEST_CASE(the_parts_of_a_record_are_changed, Changing) {
    const std::int64_t next = scene->nextDocumentId();
    run(command::addPart(of("atlas"), "torso", image::Area{ .corner = glm::uvec2(0U), .size = glm::uvec2(8U, 32U) }));
    BOOST_REQUIRE_EQUAL(now().parts.size(), 4U);
    BOOST_CHECK_EQUAL(now().parts[3].id, next);
    BOOST_CHECK_EQUAL(now().parts[3].name, "torso.001");
    run(command::addPart(of("atlas"), "", std::nullopt));
    BOOST_CHECK_EQUAL(now().parts[4].name, "atlas");
    BOOST_CHECK(!now().parts[4].area);

    run(command::renamePart(of("atlas", "torso.001"), "leg"));
    BOOST_CHECK_EQUAL(now().parts[3].name, "leg");
    const image::Area area{ .corner = glm::uvec2(1U, 2U), .size = glm::uvec2(3U, 4U) };
    run(command::placePart(of("atlas", "torso"), area));
    BOOST_CHECK(now().parts[1].area == area);
    BOOST_CHECK_EQUAL(now().parts[1].id, atlas->parts[1].id);
    run(command::placePart(of("atlas", "torso"), std::nullopt));
    BOOST_CHECK(!now().parts[1].area);
    run(command::removePart(of("atlas", "leg")));
    BOOST_CHECK_EQUAL(now().parts.size(), 4U);
    // the id of a part that has gone is not given again
    run(command::addPart(of("atlas"), "leg", std::nullopt));
    BOOST_CHECK_EQUAL(now().parts[4].id, next + 2);
}

/**
 * The parts set keep their layers, and an undo gives back those that went.
 **/
BOOST_FIXTURE_TEST_CASE(a_records_layers_are_set_and_put_back, Changing) {
    const image::Layer brim{ .id = 7U, .name = "Brim", .frame = { .corner = glm::ivec2(-3, 2), .size = glm::uvec2(20U, 9U) }, .image = "assets/layers/brim.png" };
    const image::Layer crown{ .name = "Crown", .frame = { .corner = glm::ivec2(4, 4), .size = glm::uvec2(5U, 6U) }, .image = "assets/layers/crown.png" };
    const image::Part whole = scene->images().back()->parts.front();
    run(command::setParts(of("hat"), { { .id = whole.id, .name = "brim", .layer = brim }, { .name = "crown", .layer = crown } }));
    const std::vector<image::Part> layered = scene->images().back()->parts;
    BOOST_REQUIRE_EQUAL(layered.size(), 2U);
    BOOST_CHECK_EQUAL(layered[0].id, whole.id);
    BOOST_CHECK(layered[0].layer == brim);
    BOOST_CHECK(layered[1].layer == crown);

    run(command::renamePart(of("hat", "brim"), "edge"));
    BOOST_CHECK(scene->images().back()->parts[0].layer == brim);
    BOOST_CHECK_EQUAL(refused(command::placePart(of("hat", "edge"), std::nullopt)), "place image part: edge is a layer, whose place comes from its painted file");

    image::Layer painted = crown;
    painted.missing = true;
    painted.image = "assets/layers/crown2.png";
    run(command::setParts(of("hat"), { { .id = layered[1].id, .name = "crown", .layer = painted } }));
    BOOST_CHECK(scene->layersNamed().contains("assets/layers/crown.png"));
    run(command::Change::remove(of("hat")));
    BOOST_CHECK_EQUAL(scene->images().size(), 1U);
}

/**
 * A record that a figure shows cannot be removed, nor lose the part shown.
 **/
BOOST_FIXTURE_TEST_CASE(what_is_shown_is_not_removed, Changing) {
    const std::string figureName = figure->name();
    const std::vector<image::File> before = held();
    BOOST_CHECK_EQUAL(refused(command::Change::remove(of("atlas"))), "remove image: atlas cannot be removed: its part 'whole' is shown by " + figureName);
    BOOST_CHECK_EQUAL(refused(command::removePart(of("atlas", "torso"))),
        "remove image part: atlas cannot be changed: its part 'torso' is shown by " + figureName);
    BOOST_CHECK_EQUAL(refused(command::setParts(of("atlas"), {})), "image parts: atlas cannot be changed: its part 'whole' is shown by " + figureName);
    BOOST_CHECK(held() == before);
    run(command::Change::remove(of("hat")));
    BOOST_CHECK_EQUAL(scene->images().size(), 1U);
}

/**
 * Whatever the scene could not hold is refused when the change is made up, and gives no id away.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_says_why_it_is_refused, Changing) {
    const std::vector<image::File> before = held();
    const std::int64_t next = scene->nextDocumentId();
    BOOST_CHECK_EQUAL(refused(command::rename(of("coat"), "cape")), "rename image: there is no image called coat");
    BOOST_CHECK_EQUAL(refused(command::Change::remove(of("coat"))), "remove image: there is no image called coat");
    BOOST_CHECK_EQUAL(refused(command::rename(of("atlas"), "")), "rename image: a name is given");
    BOOST_CHECK_EQUAL(refused(command::scale(of("atlas"), 0.0F)),
        "image pixels per unit: atlas cannot be changed: its pixels to a unit are not above zero");
    BOOST_CHECK_EQUAL(refused(command::moveTo(of("atlas"), { .file = directory / "assets" / "hat.png", .size = glm::uvec2(64U, 32U) })),
        "image path: the image hat names assets/hat.png already");
    BOOST_CHECK_EQUAL(refused(command::moveTo(of("atlas"), { .file = directory / "small.png", .size = glm::uvec2(16U) })),
        "image path: atlas cannot be changed: its part 'torso' is empty or is not within the image");
    BOOST_CHECK_EQUAL(refused(command::addPart(of("atlas"), "far", image::Area{ .corner = glm::uvec2(60U, 0U), .size = glm::uvec2(5U, 1U) })),
        "add image part: atlas cannot be changed: its part 'far' is empty or is not within the image");
    BOOST_CHECK_EQUAL(refused(command::renamePart(of("atlas", "torso"), "")), "rename image part: a name is given");
    BOOST_CHECK_EQUAL(refused(command::renamePart(of("atlas", "foot"), "leg")), "rename image part: atlas has no part called foot");
    const std::string another = "' has another's id, or one the document has not given";
    BOOST_CHECK_EQUAL(refused(command::setParts(of("hat"), { { .id = atlas->parts[1].id, .name = "mine" } })),
        "image parts: hat cannot be changed: its part 'mine" + another);
    BOOST_CHECK_EQUAL(refused(command::setParts(of("hat"), { { .id = next, .name = "late" } })), "image parts: hat cannot be changed: its part 'late" + another);
    BOOST_CHECK(held() == before);
    BOOST_CHECK_EQUAL(scene->nextDocumentId(), next);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
