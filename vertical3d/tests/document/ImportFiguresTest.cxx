/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/HeldImages.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <expected>
#include <string>
#include <tuple>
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

namespace item = v3d::editor::scene::item;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::test::look;

/**
 * A document whose project is in a directory of the temporary directory, which is removed before
 * and after the case.
 **/
struct Desk {
    Desk() : directory(boost::filesystem::temp_directory_path() / "v3d_document_import_figures"), project(directory / "project") {
        boost::filesystem::remove_all(directory);
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(directory, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    Outcome import(const std::string& name, const std::string& clip = "") const {
        return document->importScene(boost::filesystem::path(V3D_RIG_DATA) / name, clip);
    }

    boost::shared_ptr<item::flat::Figure> figure(const std::string& name) const {
        const boost::shared_ptr<item::flat::Figure> found = item::as<item::flat::Figure>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no figure");
        return found;
    }

    boost::filesystem::path directory;
    boost::filesystem::path project;
    boost::shared_ptr<Document> document;
};

/** The names of the files in a folder, in order. **/
std::vector<std::string> filesIn(const boost::filesystem::path& folder) {
    std::vector<std::string> names;
    for (const boost::filesystem::directory_entry& each : boost::filesystem::directory_iterator(folder)) {
        names.push_back(each.path().filename().string());
    }
    std::ranges::sort(names);
    return names;
}

BOOST_AUTO_TEST_SUITE(document_import_figures_test)

/**
 * A figure and its image come in as one change, which one undo takes back, and a second import of
 * the file shows the same record of the image. What was read is there once the project is saved and
 * read again.
 **/
BOOST_FIXTURE_TEST_CASE(a_rig_is_one_change, Desk) {
    const Outcome imported = import("figure.glb");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), (imported ? std::string() : imported.error().reason));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
    BOOST_CHECK_EQUAL(figure("figure")->setup().slots.size(), 6U);
    BOOST_REQUIRE_EQUAL(document->scene()->images().size(), 1U);
    BOOST_CHECK_EQUAL(document->scene()->images().front()->path, "assets/textures/atlas.png");
    BOOST_CHECK(document->scene()->images().front()->size == glm::uvec2(64U));
    BOOST_CHECK(boost::filesystem::exists(project / Document::TEXTURES / "atlas.png"));
    const std::string once = look(*document->scene());

    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK(document->scene()->images().empty());
    std::ignore = document->redo();
    BOOST_CHECK_EQUAL(look(*document->scene()), once);

    BOOST_REQUIRE(import("figure.glb").has_value());
    BOOST_CHECK_EQUAL(figure("figure.001")->setup().slots.size(), 6U);
    BOOST_CHECK_EQUAL(document->scene()->images().size(), 1U);
    BOOST_CHECK(figure("figure.001")->setup().attachments.front().images() == figure("figure")->setup().attachments.front().images());
    BOOST_CHECK_EQUAL(filesIn(project / Document::TEXTURES).size(), 1U);

    figure("figure")->lit(true);
    const std::string twice = look(*document->scene());
    const std::expected<void, v3d::type::Failure> saved = document->save();
    BOOST_REQUIRE_MESSAGE(saved.has_value(), (saved ? std::string() : saved.error().reason));
    Document read(boost::make_shared<v3d::log::Logger>(), project);
    const std::expected<void, v3d::type::Failure> opened = read.open(project / v3d::editor::store::Project::MANIFEST);
    BOOST_REQUIRE_MESSAGE(opened.has_value(), (opened ? std::string() : opened.error().reason));
    BOOST_CHECK_EQUAL(look(*read.scene()), twice);
    BOOST_CHECK(item::as<item::flat::Figure>(read.scene()->named("figure"))->lit());
    BOOST_CHECK(!item::as<item::flat::Figure>(read.scene()->named("figure.001"))->lit());
}

/**
 * An import that keeps all of a rig says nothing is left out. The rig is a fixture's without what
 * the editor cannot hold: its constraints, its events, and the keys of anything but its joints.
 **/
BOOST_FIXTURE_TEST_CASE(a_rig_kept_whole_leaves_nothing_out, Desk) {
    v3d::interchange::Read read = v3d::interchange::gltf::read((boost::filesystem::path(V3D_RIG_DATA) / "figure.glb").string(), {});
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    BOOST_REQUIRE_EQUAL(read->scene.figures.size(), 1U);
    v3d::interchange::figure::Figure& whole = read->scene.figures.front();
    whole.rig.constraints.clear();
    whole.rig.events.clear();
    BOOST_REQUIRE_EQUAL(whole.clips.size(), 1U);
    const v3d::animation::rig::Clip& played = whole.clips.front();
    BOOST_REQUIRE(!played.joints.empty());
    whole.clips = { { .name = played.name, .duration = played.duration, .joints = played.joints } };
    boost::filesystem::create_directories(directory);
    const boost::filesystem::path file = directory / "whole.glb";
    const std::expected<std::vector<std::string>, v3d::type::Failure> written = v3d::interchange::gltf::write(read->scene, file.string());
    BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));

    const Outcome imported = document->importScene(file);
    BOOST_REQUIRE_MESSAGE(imported.has_value(), (imported ? std::string() : imported.error().reason));
    BOOST_CHECK_EQUAL(imported->message, "imported " + std::to_string(document->scene()->count()) + " items from whole.glb");
    BOOST_CHECK_EQUAL(figure("figure")->setup().slots.size(), 6U);
}

/**
 * A clip no figure has is refused, and so is an image with a part the scene has that is outside the
 * image as it is now. Neither changes the document.
 **/
BOOST_FIXTURE_TEST_CASE(an_import_that_cannot_be_is_refused, Desk) {
    const Outcome unnamed = import("figure.glb", "dance");
    BOOST_REQUIRE(!unnamed.has_value());
    BOOST_CHECK_EQUAL(unnamed.error().reason, "import: no figure in figure.glb has a clip called dance");
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK(import("figure.glb", "wave").has_value());

    v3d::editor::scene::image::File larger = *document->scene()->images().front();
    larger.size = glm::uvec2(128U);
    larger.parts.push_back({ .id = document->scene()->nextDocumentId(), .name = "corner",
        .area = v3d::editor::scene::image::Area{ .corner = glm::uvec2(100U), .size = glm::uvec2(20U) } });
    document->scene()->nextDocumentId(larger.parts.back().id + 1);
    BOOST_REQUIRE(document->scene()->replace(larger).has_value());
    const std::string before = look(*document->scene());
    const Outcome refused = import("figure.glb");
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK(refused.error().reason.starts_with("import: atlas.png cannot be used: "));
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
}

/**
 * Whatever a file calls its images, each is written in the folder it is given and nowhere else.
 **/
BOOST_FIXTURE_TEST_CASE(an_image_is_written_in_its_folder_alone, Desk) {
    const std::vector<std::string> names{ "../out.png", "..\\..\\up.png", "C:\\drive.png", "/root.png", "..", ". .", "", "con.png", "a:stream.png", "fine.png" };
    std::vector<v3d::interchange::Image> images;
    std::vector<v3d::editor::scene::exchange::Import::Picture> pictures;
    for (const std::string& name : names) {
        images.push_back({ .name = name, .bytes = "the bytes of " + name });
        pictures.push_back({ .file = { .id = {}, .name = name, .path = name } });
    }
    images.push_back({ .name = "unnamed.png", .bytes = "nothing shows this" });
    const boost::filesystem::path folder = project / "assets" / "textures";
    std::vector<v3d::material::Material> materials;
    BOOST_REQUIRE(v3d::editor::document::keepImages(images, folder, &materials, &pictures).has_value());
    BOOST_CHECK((filesIn(folder) == std::vector<std::string>{ ".._.._up.png", ".._out.png", "C__drive.png", "_con.png", "_root.png", "a_stream.png", "fine.png",
        "image", "image_1", "image_2" }));
    BOOST_CHECK((filesIn(directory) == std::vector<std::string>{ "project" }));
    BOOST_CHECK((filesIn(project) == std::vector<std::string>{ "assets" }));
    for (const v3d::editor::scene::exchange::Import::Picture& picture : pictures) {
        BOOST_CHECK_EQUAL(boost::filesystem::path(picture.file.path).parent_path().generic_string(), folder.generic_string());
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
