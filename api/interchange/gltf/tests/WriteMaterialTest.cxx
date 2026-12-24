/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/File.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Looks.h>
#include <api/material/Attribute.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/tests/Required.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Imported;
using v3d::interchange::MaterialTools;
using v3d::interchange::Mesh;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Domain;
using v3d::interchange::test::channel;
using v3d::interchange::test::checkSurface;
using v3d::interchange::test::colour;
using v3d::interchange::test::flag;
using v3d::interchange::test::from;
using v3d::interchange::test::image;
using v3d::interchange::test::Inputs;
using v3d::interchange::test::number;
using v3d::interchange::test::whole;
using v3d::material::Attribute;
using v3d::material::Composition;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::test::required;
using Channel = Texture::Channel;

const char* const SRGB = "srgb_rec709_scene";

/** What a write gave: the file read back, its notes, and the images it asked to be composed. **/
struct Written {
    Imported read;
    std::vector<std::string> notes;
    std::vector<Composition> composed;
    boost::json::object document;
};

std::string path(const std::string& name) {
    return boost::filesystem::absolute("data/textures/" + name).generic_string();
}

/** A material of a name with inputs set on its surface. **/
Material material(const std::string& name, const Inputs& inputs) {
    Material made = Material::make(name);
    required(made.surface).inputs = inputs;
    return made;
}

/** A square of two faces, each in a slot of its own when there are two materials or more. **/
Mesh square(const std::string& name, const std::vector<std::size_t>& materials) {
    Mesh mesh;
    mesh.name = name;
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 2.0F, 0.0F }, { 0.0F, 2.0F, 0.0F } };
    mesh.counts = { 3, 3 };
    mesh.indices = { 0, 1, 2, 0, 2, 3 };
    mesh.uvs.push_back({ .name = "uv", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } } });
    mesh.uvs.push_back({ .name = "detail", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 2.0F, 0.0F }, { 2.0F, 2.0F }, { 0.0F, 2.0F } } });
    for (const std::size_t each : materials) {
        mesh.slots.push_back({ .name = "slot" + std::to_string(each), .material = each });
    }
    if (!materials.empty()) {
        mesh.faceSlots = { 0, materials.size() > 1 ? 1 : 0 };
    }
    return mesh;
}

/** A scene of a node for each mesh. **/
Scene sceneOf(std::vector<Material> materials, std::vector<Mesh> meshes) {
    Scene scene;
    scene.materials = std::move(materials);
    scene.meshes = std::move(meshes);
    for (std::size_t index = 0; index < scene.meshes.size(); index++) {
        v3d::interchange::Node node;
        node.name = scene.meshes[index].name;
        node.mesh = index;
        scene.nodes.push_back(node);
    }
    return scene;
}

/** Write a scene and read the file back. Every image asked for is one of the fixtures'. **/
Written write(const Scene& scene, const std::string& name) {
    boost::filesystem::create_directories("written");
    Written made;
    MaterialTools tools;
    tools.materialx = V3D_MATERIALX_LIBRARIES;
    tools.convert = [](const glm::vec3& value, const std::string& space) -> std::expected<glm::vec3, v3d::type::Failure> {
        return space == "half" ? value * 0.5F : value;
    };
    tools.compose = [&made](const Composition& composition) -> std::expected<std::string, v3d::type::Failure> {
        made.composed.push_back(composition);
        return required(v3d::asset::readFile(path("packed.png")));
    };
    const std::string file = "written/" + name;
    const auto notes = v3d::interchange::gltf::write(scene, file, tools);
    if (!notes) {
        throw std::runtime_error(notes.error().describe());
    }
    made.notes = *notes;
    const v3d::interchange::Read read = v3d::interchange::gltf::read(file, V3D_MATERIALX_LIBRARIES);
    if (!read) {
        throw std::runtime_error(read.error().describe());
    }
    made.read = *read;
    if (name.ends_with(".gltf")) {
        made.document = boost::json::parse(required(v3d::asset::readFile(file))).as_object();
    }
    return made;
}

bool noted(const std::vector<std::string>& notes, const std::string& text) {
    return std::ranges::any_of(notes, [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

/**
 * An input whose texture names its file alone, since a file written holds its images elsewhere.
 **/
Input bare(Input input) {
    if (Texture* const texture = std::get_if<Texture>(&input)) {
        texture->file = boost::filesystem::path(texture->file).filename().string();
    }
    return input;
}

/** Check that every material came back with the inputs it was written with. **/
void checkSame(const Imported& read, const Scene& scene) {
    BOOST_REQUIRE_EQUAL(read.scene.materials.size(), scene.materials.size());
    for (const Material& each : scene.materials) {
        Inputs expected;
        for (const auto& [name, input] : required(each.surface).inputs) {
            Input held = bare(input);
            if (Texture* const texture = std::get_if<Texture>(&held); texture != nullptr && name == "specular_roughness_anisotropy") {
                // glTF's texture says which way the highlight runs too, so it is always composed
                texture->file = each.name + "_" + name + ".png";
            }
            expected.emplace(name, held);
        }
        checkSurface(read, each.name, expected);
    }
}

/** One material of every lobe that glTF holds, with a constant or a texture on each input. **/
std::vector<Material> everyLobe() {
    Texture base = image(path("base.png"), SRGB);
    base.uvs = "TEXCOORD_1";
    base.wrapU = Texture::Wrap::Mirror;
    base.wrapV = Texture::Wrap::Clamp;
    base.filter = Texture::Filter::Closest;
    base.offset = glm::vec2(0.25F, 0.5F);
    base.rotation = 0.5F;
    base.uvScale = glm::vec2(2.0F, 3.0F);
    base.scale = glm::vec4(0.5F, 0.6F, 0.7F, 1.0F);
    Texture bumps = image(path("bumps.png"), "data");
    bumps.normalScale = 0.5F;
    const std::string packed = path("packed.png");
    return {
        material("Mapped", { { "base_color", base }, { "base_metalness", channel(packed, Channel::Blue, { .scale = 0.5F }) },
            { "specular_roughness", channel(packed, Channel::Green) }, { "geometry_normal", bumps },
            { "emission_color", image(path("glow.png"), SRGB) }, { "emission_luminance", number(3.0F) } }),
        material("Plastic", { { "base_color", colour(0.1F, 0.2F, 0.3F) }, { "specular_roughness", number(0.6F) }, { "specular_weight", number(0.5F) },
            { "specular_color", colour(0.9F, 0.8F, 0.7F) }, { "specular_ior", number(1.8F) }, { "specular_roughness_anisotropy", number(0.4F) } }),
        material("Glass", { { "base_color", colour(1.0F, 1.0F, 1.0F) }, { "specular_roughness", number(0.0F) }, { "transmission_weight", number(1.0F) },
            { "transmission_color", colour(0.2F, 0.8F, 0.6F) }, { "transmission_depth", number(0.5F) }, { "transmission_dispersion_scale", number(0.25F) } }),
        material("Pane", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "transmission_weight", number(0.5F) }, { "transmission_color", colour(0.5F, 0.6F, 0.7F) },
            { "geometry_thin_walled", flag(true) } }),
        material("Paper", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "subsurface_weight", number(0.4F) }, { "subsurface_color", colour(0.9F, 0.5F, 0.4F) },
            { "subsurface_scatter_anisotropy", number(1.0F) }, { "geometry_thin_walled", flag(true) } }),
        material("Coated", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "coat_weight", number(0.8F) }, { "coat_roughness", number(0.1F) }, { "coat_ior", number(1.5F) },
            { "geometry_coat_normal", bumps } }),
        material("Cloth", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "fuzz_weight", number(1.0F) }, { "fuzz_color", colour(0.6F, 0.5F, 0.4F) },
            { "fuzz_roughness", number(0.35F) } }),
        material("Bubble", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "thin_film_weight", number(0.7F) }, { "thin_film_thickness", number(0.3F) },
            { "thin_film_ior", number(1.33F) } }),
        material("Faded", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "geometry_opacity", number(0.25F) } }),
    };
}

BOOST_AUTO_TEST_SUITE(gltf_write_material_test)

BOOST_AUTO_TEST_CASE(gltf_every_lobe_comes_back_test) {
    std::vector<Mesh> meshes;
    std::vector<Material> materials = everyLobe();
    for (std::size_t index = 0; index < materials.size(); index++) {
        meshes.push_back(square("square" + std::to_string(index), { index }));
        // the set a texture reads by the name glTF gives it back by
        meshes.back().uvs[1].name = "TEXCOORD_1";
    }
    const Scene scene = sceneOf(std::move(materials), std::move(meshes));

    for (const std::string name : { "lobes.glb", "lobes.gltf" }) {
        BOOST_TEST_CONTEXT(name) {
            const Written written = write(scene, name);
            BOOST_CHECK(written.composed.empty());
            for (const std::string& note : written.notes) {
                BOOST_ERROR(note);
            }
            checkSame(written.read, scene);
        }
    }
    // a .glb holds its images, and a .gltf names them in a folder of its own
    BOOST_CHECK(boost::filesystem::is_regular_file("written/lobes_textures/base.png"));
}

/** What real exporters write comes back through the writer as it was read. **/
BOOST_AUTO_TEST_CASE(gltf_fixtures_come_back_test) {
    for (const std::string name : { "materials.glb", "materials.gltf", "extensions.gltf" }) {
        BOOST_TEST_CONTEXT(name) {
            const v3d::interchange::Read read = v3d::interchange::gltf::read("data/" + name, V3D_MATERIALX_LIBRARIES);
            BOOST_REQUIRE(read.has_value());
            const Written written = write(read->scene, "again " + name);
            checkSame(written.read, read->scene);
            BOOST_REQUIRE_EQUAL(written.read.scene.meshes.size(), read->scene.meshes.size());
            for (std::size_t mesh = 0; mesh < read->scene.meshes.size(); mesh++) {
                BOOST_CHECK(written.read.scene.meshes[mesh].slots == read->scene.meshes[mesh].slots);
                // the faces come back by their slots, those of none last
                std::vector<std::int32_t> before = read->scene.meshes[mesh].faceSlots;
                std::vector<std::int32_t> after = written.read.scene.meshes[mesh].faceSlots;
                std::ranges::sort(before);
                std::ranges::sort(after);
                BOOST_CHECK(before == after);
            }
        }
    }
}

/** A mesh is one primitive to a slot, and the faces that wear nothing read back in no slot. **/
BOOST_AUTO_TEST_CASE(gltf_a_primitive_is_a_slot_test) {
    Mesh pair = square("pair", { 1, 0 });
    Mesh half = square("half", { 0 });
    half.faceSlots = { Mesh::NO_SLOT, 0 };
    const Mesh bare = square("bare", {});
    const Scene scene = sceneOf({ material("Red", { { "base_color", colour(1.0F, 0.0F, 0.0F) } }), material("Blue", { { "base_color", colour(0.0F, 0.0F, 1.0F) } }) },
        { pair, half, bare });
    const Written written = write(scene, "slots.gltf");

    BOOST_CHECK(written.notes.empty());
    const boost::json::array& materials = written.document.at("materials").as_array();
    BOOST_REQUIRE_EQUAL(materials.size(), 3U);
    // glTF's own default is a metal, so the plain material says it is none
    BOOST_CHECK_EQUAL(materials[2].at("pbrMetallicRoughness").at("metallicFactor").to_number<double>(), 0.0);
    BOOST_CHECK(std::ranges::all_of(materials, [](const boost::json::value& each) { return each.at("doubleSided").as_bool(); }));

    BOOST_CHECK_EQUAL(written.read.scene.materials.size(), 2U);
    const std::vector<Mesh>& meshes = written.read.scene.meshes;
    BOOST_REQUIRE_EQUAL(meshes.size(), 3U);
    BOOST_REQUIRE_EQUAL(meshes[0].slots.size(), 2U);
    BOOST_CHECK_EQUAL(meshes[0].slots[0].name, "Blue");
    BOOST_CHECK(meshes[0].faceSlots == std::vector<std::int32_t>({ 0, 1 }));
    // the faces of a slot come before those of none
    BOOST_CHECK(meshes[1].faceSlots == std::vector<std::int32_t>({ 0, Mesh::NO_SLOT }));
    BOOST_CHECK(meshes[2].slots.empty());
    BOOST_CHECK(meshes[2].faceSlots.empty());
}

/**
 * glTF multiplies a base colour by COLOR_0, so it is only the colours of a mesh that reads them.
 **/
BOOST_AUTO_TEST_CASE(gltf_colours_are_the_base_or_an_attribute_test) {
    const auto coloured = [](const std::string& name, const std::vector<std::size_t>& materials) {
        Mesh mesh = square(name, materials);
        mesh.colors.push_back({ .name = "color", .domain = Domain::Point, .values = std::vector<glm::vec4>(4, glm::vec4(0.1F, 0.2F, 0.3F, 1.0F)) });
        return mesh;
    };
    const Scene scene = sceneOf({ material("Tinted", { { "base_color", Attribute { .name = "color" } } }), material("Red", { { "base_color", colour(1.0F, 0.0F, 0.0F) } }) },
        { coloured("tinted", { 0 }), coloured("red", { 1 }), coloured("bare", {}) });
    const Written written = write(scene, "colours.glb");

    BOOST_CHECK_EQUAL(written.notes.size(), 1U);
    BOOST_CHECK(noted(written.notes, "mesh red's colours"));
    checkSurface(written.read, "Tinted", { { "base_color", Attribute { .name = "COLOR_0" } } });
    const std::vector<Mesh>& meshes = written.read.scene.meshes;
    BOOST_CHECK_EQUAL(meshes[0].colors.size(), 1U);
    BOOST_CHECK(meshes[1].colors.empty());
    BOOST_CHECK_EQUAL(meshes[1].others.size(), 1U);
    BOOST_CHECK_EQUAL(meshes[2].colors.size(), 1U);
    BOOST_CHECK(written.read.notes.empty());
}

/**
 * An image glTF cannot read as it is is composed, with the channels glTF reads and one elsewhere.
 **/
BOOST_AUTO_TEST_CASE(gltf_images_are_composed_test) {
    Texture down = image(path("bumps.png"), "data");
    down.green = Texture::Green::Down;
    Texture linear = image(path("base.png"), "lin_ap1_scene");
    linear.scale = glm::vec4(0.5F, 0.5F, 0.5F, 1.0F);
    const Scene scene = sceneOf({ material("Apart", { { "base_metalness", channel(path("bumps.png"), Channel::Red) },
            { "specular_roughness", channel(path("packed.png"), Channel::Green, { .scale = 0.5F, .bias = 0.25F }) }, { "geometry_normal", down }, { "base_color", linear } }),
        material("Rough", { { "base_metalness", number(0.5F) }, { "specular_roughness", channel(path("packed.png"), Channel::Green, { .scale = 0.5F }) } }) },
        { square("apart", { 0 }), square("rough", { 1 }) });
    const Written written = write(scene, "composed.gltf");

    BOOST_CHECK(written.notes.empty());
    BOOST_REQUIRE_EQUAL(written.composed.size(), 4U);
    const Composition& base = written.composed[0];
    BOOST_CHECK_EQUAL(required(base.colour).colourSpace, "lin_ap1_scene");
    BOOST_CHECK_EQUAL(base.colourSpace, SRGB);
    // the scale is glTF's factor, so the image holds none of it
    BOOST_CHECK(required(base.colour).scale == glm::vec4(1.0F));
    const Composition& packed = written.composed[1];
    BOOST_CHECK(!packed.colour);
    BOOST_REQUIRE_EQUAL(packed.channels.size(), 2U);
    BOOST_CHECK(std::get<Texture>(packed.channels.at(Channel::Blue)).channel == Channel::Red);
    // a factor adds nothing, so the image holds what is added
    BOOST_CHECK_EQUAL(std::get<Texture>(packed.channels.at(Channel::Green)).bias.x, 0.25F);
    BOOST_CHECK(written.composed[2].normal);
    BOOST_CHECK(required(written.composed[2].colour).green == Texture::Green::Down);
    BOOST_CHECK(written.composed[3].channels.at(Channel::Blue) == Input(number(1.0F)));

    checkSurface(written.read, "Rough", { { "base_metalness", channel("Rough_metallic_roughness.png", Channel::Blue, { .scale = 0.5F }) },
        { "specular_roughness", channel("Rough_metallic_roughness.png", Channel::Green, { .scale = 0.5F }) } });
}

/** An image the scene holds within itself is a file while it is composed, and not after. **/
BOOST_AUTO_TEST_CASE(gltf_an_image_within_a_scene_is_composed_test) {
    Scene scene = sceneOf({ material("Within", { { "base_metalness", channel("held.png", Channel::Red) } }) }, { square("within", { 0 }) });
    scene.images.push_back({ .name = "held.png", .bytes = required(v3d::asset::readFile(path("base.png"))) });
    const Written written = write(scene, "within.glb");

    BOOST_REQUIRE_EQUAL(written.composed.size(), 1U);
    const std::string file = std::get<Texture>(written.composed.front().channels.at(Channel::Blue)).file;
    BOOST_CHECK(boost::filesystem::path(file).is_absolute());
    BOOST_CHECK(!boost::filesystem::exists(file));
    BOOST_CHECK_EQUAL(written.read.scene.images.size(), 1U);
}

/** With no tools, only an image in glTF's own form is written, and each other has a note. **/
BOOST_AUTO_TEST_CASE(gltf_without_tools_an_image_is_left_out_test) {
    const Scene scene = sceneOf({ material("Apart", { { "base_metalness", channel(path("bumps.png"), Channel::Red) } }) }, { square("apart", { 0 }) });
    const auto notes = v3d::interchange::gltf::write(scene, "written/no tools.glb");
    BOOST_REQUIRE(notes.has_value());
    BOOST_REQUIRE_EQUAL(notes->size(), 1U);
    BOOST_CHECK(noted(*notes, "material Apart's metallic_roughness"));
}

/** A mask read from either file's own surface is glTF's mask again. **/
BOOST_AUTO_TEST_CASE(gltf_a_mask_is_written_test) {
    Material leaf = material("Leaf", { { "base_color", image(path("leaf.png"), SRGB) }, { "geometry_opacity", from("mask", "geometry_opacity_out") } });
    leaf.nodes["mask"] = { .definition = "ND_gltf_pbr_to_open_pbr_surface",
        .inputs = { { "alpha", channel(path("leaf.png"), Channel::Alpha) }, { "alpha_mode", whole(1) }, { "alpha_cutoff", number(0.3F) } } };
    Material usd = material("Usd", { { "geometry_opacity", from("mask", "geometry_opacity_out") } });
    usd.nodes["mask"] = { .definition = "ND_UsdPreviewSurface_to_open_pbr_surface",
        .inputs = { { "opacity", channel(path("leaf.png"), Channel::Alpha) }, { "opacityThreshold", number(0.7F) } } };
    const Written written = write(sceneOf({ leaf, usd }, { square("leaf", { 0 }), square("usd", { 1 }) }), "mask.gltf");

    BOOST_CHECK(written.notes.empty());
    const boost::json::array& materials = written.document.at("materials").as_array();
    for (const auto& [place, cutoff] : { std::pair(0U, 0.3), std::pair(1U, 0.7) }) {
        BOOST_CHECK(materials[place].at("alphaMode") == "MASK");
        BOOST_CHECK_CLOSE(materials[place].at("alphaCutoff").to_number<double>(), cutoff, 0.001);
        BOOST_CHECK(materials[place].at("pbrMetallicRoughness").as_object().contains("baseColorTexture"));
    }
}

/** What glTF has no place for is noted by its input, and what does not show is not. **/
BOOST_AUTO_TEST_CASE(gltf_what_is_left_out_is_noted_test) {
    Material odd = material("Odd", { { "base_diffuse_roughness", number(0.5F) }, { "coat_color", colour(1.0F, 0.0F, 0.0F) }, { "coat_darkening", number(1.0F) },
        { "specular_roughness", from("noise") }, { "base_color", Attribute { .name = "wear" } }, { "subsurface_weight", number(0.5F) },
        { "subsurface_color", colour(0.0F, 0.0F, 0.0F) } });
    odd.nodes["noise"] = { .definition = "ND_noise2d_float", .inputs = {} };
    Material moved = material("Moved", { { "coat_weight", number(1.0F) }, { "coat_color", colour(1.0F, 0.0F, 0.0F) }, { "coat_ior", number(1.7F) },
        { "base_color", Constant { .type = v3d::material::Type::Color3, .value = glm::vec3(0.8F), .colourSpace = "half" } } });
    moved.displacement = v3d::material::Shader { .definition = "ND_displacement_float", .version = {}, .inputs = {} };
    const Written written = write(sceneOf({ odd, moved }, { square("odd", { 0 }), square("moved", { 1 }) }), "left out.gltf");

    for (const std::string text : { "Odd's base_diffuse_roughness", "Odd's specular_roughness is read from a pattern", "Odd's base_color is read from an attribute",
             "Odd's subsurface", "Moved's coat_color", "Moved's coat_ior", "Moved's displacement" }) {
        BOOST_CHECK_MESSAGE(noted(written.notes, text), "nothing notes " + text);
    }
    BOOST_CHECK_EQUAL(written.notes.size(), 7U);
    checkSurface(written.read, "Odd", { { "base_color", colour(0.4F, 0.4F, 0.4F) } });
    // a constant is written in linear Rec. 709
    const Material& read = v3d::interchange::test::materialNamed(written.read, "Moved");
    BOOST_CHECK(v3d::interchange::test::same(required(read.surface).inputs.at("base_color"), colour(0.4F, 0.4F, 0.4F)));
}

/** A surface of another model is translated onto OpenPBR and then written. **/
BOOST_AUTO_TEST_CASE(gltf_another_surface_is_translated_test) {
    Material preview = Material::make("Preview");
    preview.surface = v3d::material::Shader { .definition = "ND_UsdPreviewSurface_surfaceshader", .version = {},
        .inputs = { { "diffuseColor", colour(0.1F, 0.2F, 0.3F) }, { "roughness", number(0.7F) } } };
    const Written written = write(sceneOf({ preview }, { square("preview", { 0 }) }), "translated.glb");
    checkSurface(written.read, "Preview", { { "base_color", colour(0.1F, 0.2F, 0.3F) }, { "specular_roughness", number(0.7F) } });
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
