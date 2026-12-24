/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/File.h>
#include <api/asset/Writer.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <cstddef>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <variant>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::scene::item::Mesh;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::test::required;

/** How many faces wear a material, by its name, and an empty name for none. **/
using Worn = std::map<std::string, std::size_t>;

/**
 * A document whose project is in the temporary directory, and is removed before and after the
 * case.
 **/
struct Edited {
    explicit Edited(const std::string& folder = "v3d_document_import_materials") : project(boost::filesystem::temp_directory_path() / folder) {
        boost::filesystem::remove_all(project);
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
    }

    ~Edited() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Edited(const Edited&) = delete;
    Edited& operator=(const Edited&) = delete;

    /** A file of the interchange suite's. **/
    static boost::filesystem::path fixture(const std::string& name) {
        return boost::filesystem::path(V3D_INTERCHANGE_DATA) / name;
    }

    /** What an outcome tells the user: its message, or the reason it refused. **/
    static std::string said(const Outcome& outcome) {
        return outcome ? outcome->message : outcome.error().reason;
    }

    void import(const std::string& name) const {
        const Outcome imported = document->importScene(fixture(name));
        BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    }

    /** The scene's material of a name. **/
    const Material& material(const std::string& name) const {
        const boost::shared_ptr<const Material> held = document->scene()->materialNamed(name);
        if (!held) {
            throw std::runtime_error("the scene has no material " + name);
        }
        return *held;
    }

    /** The texture on an input of a material's surface. **/
    const Texture& texture(const std::string& name, const std::string& input) const {
        return std::get<Texture>(required(material(name).surface).inputs.at(input));
    }

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no mesh " + name);
        }
        return found;
    }

    Worn worn(const std::string& name) const {
        const boost::shared_ptr<Mesh> item = mesh(name);
        Worn counts;
        for (v3d::brep::Index face = 0; face < item->geometry()->faceCount(); face++) {
            const boost::shared_ptr<const Material> held = document->scene()->material(item->worn(face));
            counts[held ? held->name : std::string()]++;
        }
        return counts;
    }

    /** How many files the project's folder of imported images holds. **/
    std::ptrdiff_t written() const {
        const boost::filesystem::path folder = project / Document::TEXTURES;
        return boost::filesystem::exists(folder) ? std::distance(boost::filesystem::directory_iterator(folder), boost::filesystem::directory_iterator()) : 0;
    }

    boost::filesystem::path project;
    boost::shared_ptr<Document> document;
};

/** Check an input, whose image may be elsewhere and whose numbers as near as a file holds. **/
void checkInput(const v3d::material::Input& was, const v3d::material::Input& is) {
    BOOST_REQUIRE_EQUAL(was.index(), is.index());
    if (const Texture* const texture = std::get_if<Texture>(&was)) {
        BOOST_CHECK(boost::filesystem::exists(std::get<Texture>(is).file));
        BOOST_CHECK(std::get<Texture>(is).channel == texture->channel);
    } else if (const auto* const constant = std::get_if<v3d::material::Constant>(&was)) {
        const auto& value = std::get<v3d::material::Constant>(is).value;
        if (const float* const number = std::get_if<float>(&constant->value)) {
            BOOST_CHECK_SMALL(*number - std::get<float>(value), 0.0001F);
        } else if (const glm::vec3* const colour = std::get_if<glm::vec3>(&constant->value)) {
            BOOST_CHECK_SMALL(glm::distance(*colour, std::get<glm::vec3>(value)), 0.0001F);
        }
    }
}

/** Check that a document has another's materials, and its meshes wear them on as many faces. **/
void checkAlike(const Edited& was, const Edited& is) {
    BOOST_CHECK_EQUAL(is.document->scene()->materials().size(), was.document->scene()->materials().size());
    for (const auto& material : was.document->scene()->materials()) {
        BOOST_TEST_CONTEXT(material->name) {
            const auto& inputs = required(is.material(material->name).surface).inputs;
            for (const auto& [name, input] : required(material->surface).inputs) {
                BOOST_TEST_CONTEXT(name) {
                    BOOST_REQUIRE(inputs.contains(name));
                    checkInput(input, inputs.at(name));
                }
            }
        }
    }
    for (const auto& item : was.document->scene()->items()) {
        if (item->kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
            BOOST_CHECK(is.worn(item->name()) == was.worn(item->name()));
        }
    }
}

BOOST_AUTO_TEST_SUITE(document_import_materials_test)

/**
 * Every fixture's materials are the scene's, under the file's names, each with the inputs its
 * reader gave it. A material with no name, or with no surface, is made one the editor can use.
 **/
BOOST_AUTO_TEST_CASE(each_fixtures_materials_are_the_scenes) {
    const boost::filesystem::path libraries = v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory;
    for (const char* const name : { "materials.gltf", "materials.glb", "extensions.gltf", "materials.usda", "materials.usdz", "networks.usda" }) {
        BOOST_TEST_CONTEXT(name) {
            const Edited edited;
            edited.import(name);
            const std::string path = Edited::fixture(name).string();
            const v3d::interchange::Read read = path.find(".usd") == std::string::npos ? v3d::interchange::gltf::read(path, libraries)
                                                                                      : v3d::interchange::usd::read(path, libraries);
            BOOST_REQUIRE(read.has_value());
            BOOST_CHECK_EQUAL(edited.document->scene()->materials().size(), read->scene.materials.size());
            for (const Material& source : read->scene.materials) {
                const Material& made = edited.material(source.name);
                BOOST_CHECK_EQUAL(made.nodes.size(), source.nodes.size());
                BOOST_CHECK(made.displacement.has_value() == source.displacement.has_value());
                const v3d::material::Shader& surface = required(made.surface);
                if (!source.surface) {
                    BOOST_CHECK(surface.inputs.empty());
                    continue;
                }
                BOOST_CHECK_EQUAL(surface.inputs.size(), source.surface->inputs.size());
                for (const auto& [input, value] : source.surface->inputs) {
                    v3d::material::Input held = surface.inputs.at(input);
                    if (const Texture* const texture = std::get_if<Texture>(&value)) {
                        // the case below holds the file and the UV layer of a texture
                        std::get<Texture>(held).file = texture->file;
                        std::get<Texture>(held).uvs = texture->uvs;
                    }
                    BOOST_CHECK_MESSAGE(held == value, source.name << "'s " << input << " is not the one read");
                }
            }
        }
    }
}

/**
 * A mesh's slots come with it, and each face wears the material it wore in the file. The two
 * triangles of a quad in one slot are joined, and the mesh has no layer the file did not hold but
 * the faces' slots.
 **/
BOOST_AUTO_TEST_CASE(faces_wear_what_they_wore_in_the_file) {
    for (const char* const name : { "materials.gltf", "materials.glb", "materials.usda", "materials.usdz" }) {
        BOOST_TEST_CONTEXT(name) {
            const Edited edited;
            edited.import(name);
            BOOST_CHECK((edited.worn("Pair") == Worn{ { "Paint", 5 }, { "Brass", 1 } }));
            BOOST_CHECK((edited.worn("MappedTile") == Worn{ { "Mapped", 1 } }));
            const v3d::brep::BRep& pair = *edited.mesh("Pair")->geometry();
            BOOST_CHECK_EQUAL(pair.slots().size(), 2U);
            const v3d::brep::Layer* const slots = pair.attributes().find(v3d::brep::Attributes::MATERIAL);
            BOOST_REQUIRE(slots != nullptr);
            BOOST_CHECK(slots->domain == v3d::brep::Domain::Face);
        }
    }
    const Edited edited;
    edited.import("networks.usda");
    BOOST_CHECK((edited.worn("Finished") == Worn{ { "Open", 1 } }));
    // instances that bind one material share a geometry, and each wears it
    BOOST_CHECK((edited.worn("One") == Worn{ { "Standard", 1 } }));
    BOOST_CHECK((edited.worn("Two") == Worn{ { "Open", 1 } }));
    BOOST_CHECK((edited.worn("Three") == Worn{ { "Standard", 1 } }));
    BOOST_CHECK(edited.mesh("One")->geometry() == edited.mesh("Three")->geometry());
}

/**
 * Two triangles of one square in different slots stay two faces, and a face in no slot wears
 * nothing.
 **/
BOOST_FIXTURE_TEST_CASE(triangles_in_different_slots_are_not_joined, Edited) {
    const std::string text = R"({
  "asset": { "version": "2.0" }, "scene": 0, "scenes": [ { "nodes": [ 0 ] } ],
  "nodes": [ { "name": "Square", "mesh": 0 } ],
  "materials": [ { "name": "Red" } ],
  "meshes": [ { "name": "Square", "primitives": [
    { "attributes": { "POSITION": 1 }, "indices": 0, "material": 0 }, { "attributes": { "POSITION": 1 }, "indices": 2 } ] } ],
  "buffers": [ { "uri": "data:application/octet-stream;base64,AAABAAIAAAACAAMAAAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAACAPwAAgD8AAAAAAAAAAAAAgD8AAAAA", "byteLength": 60 } ],
  "bufferViews": [ { "buffer": 0, "byteLength": 12 }, { "buffer": 0, "byteOffset": 12, "byteLength": 48 } ],
  "accessors": [
    { "bufferView": 0, "componentType": 5123, "count": 3, "type": "SCALAR" },
    { "bufferView": 1, "componentType": 5126, "count": 4, "type": "VEC3", "min": [ 0.0, 0.0, 0.0 ], "max": [ 1.0, 1.0, 0.0 ] },
    { "bufferView": 0, "byteOffset": 6, "componentType": 5123, "count": 3, "type": "SCALAR" } ]
})";
    boost::filesystem::create_directories(project);
    BOOST_REQUIRE(v3d::asset::writeFile(project / "square.gltf", text).has_value());
    const Outcome imported = document->importScene(project / "square.gltf");
    BOOST_REQUIRE_MESSAGE(imported.has_value(), said(imported));
    BOOST_CHECK_EQUAL(said(imported), "imported 1 item and 1 material from square.gltf");
    BOOST_CHECK((worn("Square") == Worn{ { "Red", 1 }, { "", 1 } }));
}

/**
 * Blender names a mesh's first UV set st in a stage, and its textures by another name. They read
 * the first set. A texture that has a file of its own names it where it is.
 **/
BOOST_FIXTURE_TEST_CASE(a_texture_with_a_file_names_it_where_it_is, Edited) {
    import("materials.usda");
    const Texture& base = texture("Mapped", "base_color");
    BOOST_CHECK_EQUAL(base.uvs, "");
    BOOST_CHECK(boost::filesystem::equivalent(base.file, fixture("textures/base.png")));
    BOOST_CHECK_EQUAL(written(), 0);
}

/**
 * An image within a file is written into the project's assets/textures, which the import makes,
 * and the material names it there. Imported again, the file is a second scene of materials that
 * name the same images.
 **/
BOOST_FIXTURE_TEST_CASE(an_image_within_a_file_is_written_into_the_project, Edited) {
    import("materials.glb");
    BOOST_CHECK_EQUAL(written(), 5);
    const std::string glow = texture("Mapped", "emission_color").file;
    BOOST_CHECK_EQUAL(glow, boost::filesystem::absolute(project / "assets" / "textures" / "glow.png").lexically_normal().generic_string());
    BOOST_CHECK(v3d::asset::readFile(glow) == v3d::asset::readFile(fixture("textures/glow.png").string()));

    const std::size_t count = document->scene()->materials().size();
    import("materials.glb");
    BOOST_CHECK_EQUAL(written(), 5);
    BOOST_CHECK_EQUAL(document->scene()->materials().size(), 2U * count);
    BOOST_CHECK_EQUAL(texture("Mapped.001", "emission_color").file, glow);
    BOOST_CHECK((worn("Pair.001") == Worn{ { "Paint.001", 5 }, { "Brass.001", 1 } }));
}

/**
 * A node of a material's patterns names the image written too. A file of the image's name that
 * holds something else is left alone.
 **/
BOOST_FIXTURE_TEST_CASE(an_image_does_not_replace_another_file, Edited) {
    boost::filesystem::create_directories(project / Document::TEXTURES);
    BOOST_REQUIRE(v3d::asset::writeFile(project / Document::TEXTURES / "base.png", "another").has_value());
    import("materials.usdz");
    BOOST_CHECK(v3d::asset::readFile((project / Document::TEXTURES / "base.png").string()) == "another");
    const auto& file = std::get<v3d::material::Constant>(material("Mapped").nodes.at("bnode__Image_Texture_Color").inputs.at("file"));
    const std::string named = std::get<std::string>(file.value);
    BOOST_CHECK_MESSAGE(named.ends_with("/assets/textures/base_1.png"), named);
    BOOST_CHECK(v3d::asset::readFile(named) == v3d::asset::readFile(fixture("textures/base.png").string()));
}

/**
 * An import whose images cannot be written is refused, and the document is as it was.
 **/
BOOST_FIXTURE_TEST_CASE(an_import_that_cannot_write_its_images_changes_nothing, Edited) {
    boost::filesystem::create_directories(project / "assets");
    BOOST_REQUIRE(v3d::asset::writeFile(project / Document::TEXTURES, "a file").has_value());
    const Outcome refused = document->importScene(fixture("materials.glb"));
    BOOST_CHECK(!refused.has_value());
    BOOST_CHECK_MESSAGE(said(refused).find("textures could not be made") != std::string::npos, said(refused));
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK(document->scene()->materials().empty());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

/**
 * The materials come and go with the items, as one change, and are what a save writes.
 **/
BOOST_FIXTURE_TEST_CASE(imported_materials_undo_and_save_with_their_items, Edited) {
    import("materials.glb");
    const Material mapped = material("Mapped");
    const Worn pair = worn("Pair");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    std::ignore = document->undo();
    BOOST_CHECK(document->scene()->materials().empty());
    BOOST_CHECK_EQUAL(document->scene()->count(), 0U);
    BOOST_CHECK_EQUAL(written(), 5);
    std::ignore = document->redo();
    BOOST_CHECK(material("Mapped") == mapped);
    BOOST_CHECK(worn("Pair") == pair);

    BOOST_REQUIRE(document->save().has_value());
    BOOST_REQUIRE(document->open(project / v3d::editor::store::Project::MANIFEST).has_value());
    BOOST_CHECK(material("Mapped") == mapped);
    BOOST_CHECK(worn("Pair") == pair);
}

/**
 * A mesh whose material's surface is not read wears a plain one of its name, which a RIB export
 * can write.
 **/
BOOST_FIXTURE_TEST_CASE(a_surface_that_is_not_read_leaves_a_plain_material, Edited) {
    import("osl_material.usda");
    BOOST_CHECK_EQUAL(required(material("Glaze").surface).definition, std::string(v3d::material::kOpenPbrSurface));
    BOOST_REQUIRE_EQUAL(document->scene()->items().size(), 1U);
    BOOST_CHECK_EQUAL(worn(document->scene()->items().front()->name()).count("Glaze"), 1U);
    const Outcome exported = document->exportRib(project / "glaze.rib", v3d::type::camera::Profile("view"), "glaze.png");
    BOOST_CHECK_MESSAGE(exported.has_value(), said(exported));
}

/**
 * A scene's materials are exported with it, and an export imports back as the same materials on the
 * same faces, each colour with the numbers it had and each texture with its image. A .gltf and a
 * stage keep their images in a folder beside them.
 **/
BOOST_AUTO_TEST_CASE(an_export_keeps_the_materials) {
    const Edited edited;
    edited.import("materials.gltf");
    for (const std::string name : { "looks.glb", "looks.gltf", "looks.usda", "looks.usdz" }) {
        BOOST_TEST_CONTEXT(name) {
            const boost::filesystem::path file = edited.project / "exports" / name;
            const Outcome exported = edited.document->exportScene(file);
            BOOST_REQUIRE_MESSAGE(exported.has_value(), Edited::said(exported));
            const bool packed = file.extension() == ".glb" || file.extension() == ".usdz";
            BOOST_CHECK_EQUAL(boost::filesystem::exists(file.parent_path() / "looks_textures"), !packed);

            const Edited read("v3d_document_export_materials");
            const Outcome imported = read.document->importScene(file);
            BOOST_REQUIRE_MESSAGE(imported.has_value(), Edited::said(imported));
            checkAlike(edited, read);
            boost::filesystem::remove_all(file.parent_path());
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
