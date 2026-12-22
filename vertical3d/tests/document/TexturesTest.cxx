/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/textures/Preset.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <variant>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace textures = v3d::material::textures;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::scene::item::Mesh;
using v3d::material::Constant;
using v3d::material::Material;
using v3d::material::Texture;

/**
 * A document whose project holds a folder of images, with one cube in its scene. The project is in
 * the temporary directory, and is removed before and after the case.
 **/
struct Painted {
    Painted() :
        project(boost::filesystem::temp_directory_path() / "v3d_document_textures"),
        images(project / "assets" / "robot") {
        boost::filesystem::remove_all(project);
        boost::filesystem::create_directories(images);
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
        std::ignore = document->createPrimitive(Document::Primitive::Cube);
        cube = boost::dynamic_pointer_cast<Mesh>(document->scene()->items().front());
    }

    ~Painted() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Painted(const Painted&) = delete;
    Painted& operator=(const Painted&) = delete;

    void image(const std::string& name, v3d::image::Image::Format format = v3d::image::Image::Format::RGB) const {
        const v3d::image::Image made(glm::uvec2(2U), format, v3d::image::Image::ChannelType::Integer8);
        const v3d::image::Encoded bytes = v3d::image::production::encode(made, "png", "");
        if (!bytes || !v3d::asset::writeFile(images / name, *bytes)) {
            throw std::runtime_error("an image the case needs was not written");
        }
    }

    /** The scene's material of a name. **/
    const Material& material(const std::string& name) const {
        const boost::shared_ptr<const Material> held = document->scene()->materialNamed(name);
        if (!held) {
            throw std::runtime_error("the scene has no material " + name);
        }
        return *held;
    }

    boost::filesystem::path project;
    boost::filesystem::path images;
    boost::shared_ptr<Document> document;
    boost::shared_ptr<Mesh> cube;
};

/** The shader of a material's surface. **/
v3d::material::Shader& surface(Material* material) {
    if (!material->surface) {
        throw std::runtime_error("the material has no surface");
    }
    return *material->surface;
}

/** The inputs of a material's surface. **/
const std::map<std::string, v3d::material::Input>& inputs(const Material& material) {
    if (!material.surface) {
        throw std::runtime_error("the material has no surface");
    }
    return material.surface->inputs;
}

BOOST_AUTO_TEST_SUITE(document_textures_test)

/**
 * A set is read into a new material that the items given wear, as one change. An undo takes back
 * both, and a redo puts back the same material.
 **/
BOOST_FIXTURE_TEST_CASE(a_set_becomes_a_material_that_items_wear, Painted) {
    image("Robot_BaseColor.png");
    image("Robot_Normal.png");
    image("Robot_Height.png", v3d::image::Image::Format::Grey);
    const Outcome read = document->readTextures(images, { .into = { .wearers = { cube } } });
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
    BOOST_CHECK_EQUAL(read->message, "read the texture set Robot into Robot, by the preset painter-metal-rough - 1 note, which the log lists");
    BOOST_CHECK(read->undoable);
    const Material made = material("Robot");
    BOOST_CHECK_EQUAL(inputs(made).size(), 2U);
    BOOST_CHECK_EQUAL(std::get<Texture>(inputs(made).at("base_color")).file, (images / "Robot_BaseColor.png").generic_string());
    BOOST_CHECK(cube->worn(0) == made.id);

    std::ignore = document->undo();
    BOOST_CHECK(document->scene()->materials().empty());
    BOOST_CHECK(cube->worn(0).nil());
    std::ignore = document->redo();
    BOOST_CHECK(material("Robot") == made);
    BOOST_CHECK(cube->worn(0) == made.id);
}

/**
 * A set read into one of the scene's materials replaces the inputs it feeds and leaves the rest,
 * and the material keeps its name and id. Read again it changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_set_is_read_into_a_material_of_the_scenes, Painted) {
    image("Robot_BaseColor.png");
    Material gold = Material::make("Gold");
    surface(&gold).inputs["base_color"] = Texture{ .file = "old.png" };
    surface(&gold).inputs["coat_weight"] = Constant{ .type = v3d::material::Type::Float, .value = 0.5F };
    document->scene()->add(gold);

    BOOST_REQUIRE(document->readTextures(images, { .into = { .material = gold.id } }).has_value());
    BOOST_CHECK_EQUAL(document->scene()->materials().size(), 1U);
    const Material& held = material("Gold");
    BOOST_CHECK(held.id == gold.id);
    BOOST_CHECK(std::get<Texture>(inputs(held).at("base_color")).file.ends_with("Robot_BaseColor.png"));
    BOOST_CHECK(inputs(held).at("coat_weight") == inputs(gold).at("coat_weight"));
    BOOST_CHECK(cube->worn(0).nil());

    const Outcome again = document->readTextures(images, { .into = { .material = gold.id } });
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK(!again->undoable);
    BOOST_CHECK_EQUAL(again->message, "read texture set: the material holds Robot already");
    std::ignore = document->undo();
    BOOST_CHECK(material("Gold") == gold);
}

/**
 * A preset in the project's folder is read by its name. One that is not sound stops no other.
 **/
BOOST_FIXTURE_TEST_CASE(a_projects_preset_is_read_by_its_name, Painted) {
    image("robot-paint.png");
    const textures::Preset studio{ .name = "studio", .file = "<set>-<image>", .tiled = "<set>-<image>-<UDIM>",
        .images = { { .name = "paint", .channels = { { .input = "base_color", .colourSpace = "lin_ap1_scene" } } } } };
    const boost::filesystem::path presets = project / Document::TEXTURE_PRESETS;
    boost::filesystem::create_directories(presets);
    BOOST_REQUIRE(v3d::asset::writeDocument(presets / "studio.json", textures::documentOf(studio)).has_value());
    BOOST_REQUIRE(v3d::asset::writeFile(presets / "broken.json", "{").has_value());

    BOOST_CHECK(!document->readTextures(images, {}).has_value());
    BOOST_REQUIRE(document->readTextures(images, { .preset = "studio" }).has_value());
    BOOST_CHECK_EQUAL(std::get<Texture>(inputs(material("robot")).at("base_color")).colourSpace, "lin_ap1_scene");
    const Outcome unknown = document->readTextures(images, { .preset = "other" });
    BOOST_REQUIRE(!unknown.has_value());
    BOOST_CHECK_EQUAL(unknown.error().reason,
        "read texture set: there is no preset other, among painter-metal-rough, painter-openpbr, gltf, generic, studio");
}

/**
 * A folder of several sets reads the one named, and is refused with none. A refusal of any kind
 * changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_folder_of_several_sets_needs_a_name, Painted) {
    image("Head_BaseColor.png");
    image("Body_BaseColor.png");
    const Outcome unnamed = document->readTextures(images, {});
    BOOST_REQUIRE(!unnamed.has_value());
    BOOST_CHECK_EQUAL(unnamed.error().reason, "read texture set: one set is named, among Body, Head");
    const Outcome unknown = document->readTextures(images, { .set = "Arm" });
    BOOST_REQUIRE(!unknown.has_value());
    BOOST_CHECK_EQUAL(unknown.error().reason, "read texture set: there is no set Arm, among Body, Head");

    Material hair = Material::make("Hair");
    surface(&hair).definition = "ND_hair";
    document->scene()->add(hair);
    BOOST_CHECK(!document->readTextures(images, { .set = "Head", .into = { .material = hair.id } }).has_value());
    BOOST_CHECK(!document->readTextures(images, { .set = "Head", .into = { .material = v3d::material::Id::make() } }).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    BOOST_CHECK(!document->readTextures(images, { .set = "Head", .into = { .wearers = { camera } } }).has_value());
    BOOST_CHECK_EQUAL(document->scene()->materials().size(), 1U);

    BOOST_REQUIRE(document->readTextures(images, { .set = "Head" }).has_value());
    BOOST_CHECK(document->scene()->materialNamed("Head") != nullptr);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
