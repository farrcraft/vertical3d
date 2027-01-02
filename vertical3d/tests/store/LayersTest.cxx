/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Layers.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <set>
#include <string>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace image = v3d::editor::scene::image;
namespace store = v3d::editor::store;
using v3d::editor::scene::Scene;

/**
 * A project in a directory of the temporary directory, removed before and after the case.
 **/
struct Painted {
    Painted() :
        directory(boost::filesystem::temp_directory_path() / "v3d_store_layers"),
        logger(boost::make_shared<v3d::log::Logger>()),
        project(logger, directory / "first"),
        scene(boost::make_shared<Scene>()) {
        boost::filesystem::remove_all(directory);
    }

    ~Painted() {
        boost::system::error_code error;
        boost::filesystem::remove_all(directory, error);
    }

    Painted(const Painted&) = delete;
    Painted& operator=(const Painted&) = delete;

    /**
     * Where a layer's PNG is, by the digit its name repeats.
     **/
    static std::string layer(char digit) {
        return std::string(store::Layers::DIRECTORY) + "/" + std::string(40, digit) + ".png";
    }

    void write(const std::string& file) const {
        boost::filesystem::create_directories((directory / "first" / file).parent_path());
        BOOST_REQUIRE(v3d::asset::writeFile(directory / "first" / file, "pixels").has_value());
    }

    /**
     * The files the project's directory of layers still has.
     **/
    std::set<std::string> left() const {
        std::set<std::string> files;
        for (const boost::filesystem::directory_entry& each : boost::filesystem::directory_iterator(directory / "first" / store::Layers::DIRECTORY)) {
            files.insert(std::string(store::Layers::DIRECTORY) + "/" + each.path().filename().string());
        }
        return files;
    }

    /**
     * Give a scene an image file of one layer.
     **/
    static void paint(Scene* into, const std::string& png) {
        const auto held = into->add(image::File{ .id = {}, .name = "cat", .path = "cat.psd",
            .parts = { { .name = "hat", .layer = image::Layer{ .name = "hat", .image = png } } } });
        BOOST_REQUIRE_MESSAGE(held.has_value(), (held ? std::string() : held.error().reason));
    }

    /**
     * Save a scene of one layer, by its digit, as a document of its own in the project.
     **/
    void document(const std::string& file, char digit) const {
        Scene other;
        paint(&other, layer(digit));
        boost::filesystem::create_directories((directory / "first" / file).parent_path());
        BOOST_REQUIRE(store::Scene(logger).write((directory / "first" / file).string(), other).has_value());
    }

    boost::filesystem::path directory;
    boost::shared_ptr<v3d::log::Logger> logger;
    store::Project project;
    boost::shared_ptr<Scene> scene;
};

BOOST_AUTO_TEST_SUITE(store_layers_test)

/**
 * A save removes a layer nothing names. It keeps one the scene shows or once had, one a material
 * or an image file names directly, and one that another scene or its recovery database names.
 **/
BOOST_FIXTURE_TEST_CASE(a_save_removes_the_layers_nothing_names, Painted) {
    for (const char each : std::string("0123456789")) {
        write(layer(each));
    }
    paint(scene.get(), layer('0'));
    paint(scene.get(), layer('1'));
    BOOST_REQUIRE(scene->removeImage(scene->images().back()->id));
    v3d::material::Material material{ .name = "felt" };
    material.surface = { .definition = "ND_standard_surface_surfaceshader" };
    material.surface->inputs["base_color"] = v3d::material::Texture{ .file = (directory / "first" / layer('2')).string() };
    scene->add(material);
    BOOST_REQUIRE(scene->add(image::File{ .id = {}, .name = "loose", .path = layer('3') }).has_value());
    document("scenes/second.v3d", '4');
    document("scenes/shots/third.v3d", '5');
    document("autosave/second.v3d", '6');

    BOOST_REQUIRE(project.save(scene).has_value());
    BOOST_CHECK(left() == (std::set<std::string>{ layer('0'), layer('1'), layer('2'), layer('3'), layer('4'), layer('5'), layer('6') }));
}

/**
 * A scene the manifest names is asked wherever it is in the project.
 **/
BOOST_FIXTURE_TEST_CASE(a_scene_of_the_manifest_keeps_its_layers, Painted) {
    BOOST_REQUIRE(project.save(scene).has_value());
    write(layer('0'));
    write(layer('1'));
    document("shots/second.v3d", '0');
    BOOST_REQUIRE(v3d::asset::writeFile(directory / "first" / "project.json",
        R"({"version": 1, "format": "v3d-project", "name": "x", "scenes": ["scenes/main.v3d", "shots/second.v3d", "shots/lost.v3d"]})").has_value());
    BOOST_REQUIRE(project.open(directory / "first" / "project.json", scene).has_value());
    BOOST_REQUIRE(project.save(scene).has_value());
    BOOST_CHECK(left() == std::set<std::string>{ layer('0') });
}

/**
 * While another scene cannot be read nothing is removed, and the save is still made.
 **/
BOOST_FIXTURE_TEST_CASE(a_scene_that_cannot_be_read_keeps_every_layer, Painted) {
    write(layer('0'));
    write("scenes/second.v3d");
    BOOST_REQUIRE(project.save(scene).has_value());
    BOOST_CHECK(left() == std::set<std::string>{ layer('0') });
    BOOST_CHECK(!store::Layers(logger, directory / "first").removeUnused(*scene, project.scene(), {}).has_value());

    boost::filesystem::remove(directory / "first" / "scenes" / "second.v3d");
    const std::expected<std::size_t, v3d::type::Failure> removed = store::Layers(logger, directory / "first").removeUnused(*scene, project.scene(), {});
    BOOST_CHECK_EQUAL(removed.value_or(0U), 1U);
    BOOST_CHECK(left().empty());
}

/**
 * A file with a name the editor does not give is someone's own, and stays.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_the_editor_did_not_name_stays, Painted) {
    const std::set<std::string> own{ "assets/layers/hat.png", "assets/layers/" + std::string(31, 'a') + ".png", "assets/layers/" + std::string(40, 'A') + ".png",
        "assets/layers/" + std::string(40, 'a') + ".psd" };
    for (const std::string& each : own) {
        write(each);
    }
    BOOST_REQUIRE(project.save(scene).has_value());
    BOOST_CHECK(left() == own);
}

/**
 * Saving in another place takes every layer the scene has had, and leaves the first project's
 * where they are. One that is not there does not stop it.
 **/
BOOST_FIXTURE_TEST_CASE(a_project_saved_elsewhere_takes_its_layers, Painted) {
    write(layer('0'));
    write(layer('1'));
    write(layer('2'));
    paint(scene.get(), layer('0'));
    BOOST_REQUIRE(scene->removeImage(scene->images().front()->id));
    paint(scene.get(), layer('1'));
    paint(scene.get(), layer('3'));
    BOOST_REQUIRE(project.saveAs(directory / "second", scene).has_value());
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / layer('0')));
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / layer('1')));
    BOOST_CHECK(!boost::filesystem::exists(directory / "second" / layer('2')));
    BOOST_CHECK(left() == (std::set<std::string>{ layer('0'), layer('1'), layer('2') }));
}

/**
 * A layer is written once under a name made from its pixels, and a save removes it when nothing
 * names it. One with other pixels, another shape or deeper channels has another name.
 **/
BOOST_FIXTURE_TEST_CASE(a_layer_is_named_by_its_pixels, Painted) {
    using v3d::image::Image;
    const store::Layers layers(logger, directory / "first");
    const auto kept = [&layers](const Image& pixels) {
        const std::expected<std::string, v3d::type::Failure> file = layers.keep(pixels);
        BOOST_REQUIRE_MESSAGE(file.has_value(), (file ? std::string() : file.error().reason));
        return *file;
    };
    Image one(glm::uvec2(4U, 2U), Image::Format::RGBA, Image::ChannelType::Integer8);
    const std::string first = kept(one);
    // the 128 bit FNV-1a of "4 2 4 1 " and 32 bytes of zero
    BOOST_CHECK_EQUAL(first, "assets/layers/fa2ce8dd7d9284ef5378227dbb60c1c6.png");
    BOOST_CHECK_EQUAL(kept(Image(glm::uvec2(4U, 2U), Image::Format::RGBA, Image::ChannelType::Integer8)), first);
    one.data()[31] = 1;
    const std::set<std::string> all{ first, kept(one), kept(Image(glm::uvec2(2U, 4U), Image::Format::RGBA, Image::ChannelType::Integer8)),
        kept(Image(glm::uvec2(2U, 2U), Image::Format::RGBA, Image::ChannelType::Integer16)) };
    BOOST_CHECK_EQUAL(all.size(), 4U);
    BOOST_CHECK(left() == all);
    const v3d::image::Decoded read = v3d::image::Factory().read((directory / "first" / first).string());
    BOOST_REQUIRE(read.has_value());
    BOOST_CHECK_EQUAL((*read)->width(), 4U);
    BOOST_CHECK((*read)->format() == Image::Format::RGBA);
    BOOST_REQUIRE(project.save(scene).has_value());
    BOOST_CHECK(left().empty());
}

/**
 * A layer is read at the depth it was kept with, and one that is not there is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_layer_is_read_as_it_was_kept, Painted) {
    using v3d::image::Image;
    const store::Layers layers(logger, directory / "first");
    for (const Image::ChannelType depth : { Image::ChannelType::Integer8, Image::ChannelType::Integer16 }) {
        Image made(glm::uvec2(2U, 1U), Image::Format::RGBA, depth);
        for (std::size_t each = 0; each < made.size(); each++) {
            made.data()[each] = static_cast<unsigned char>(each + 1);
        }
        const auto kept = layers.keep(made);
        BOOST_REQUIRE(kept.has_value());
        const auto read = layers.read(*kept);
        BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
        BOOST_CHECK((*read)->channelType() == depth);
        BOOST_REQUIRE_EQUAL((*read)->size(), made.size());
        BOOST_CHECK(std::equal(made.data(), made.data() + made.size(), (*read)->data()));
    }
    BOOST_CHECK(!layers.read(layer('9')).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
