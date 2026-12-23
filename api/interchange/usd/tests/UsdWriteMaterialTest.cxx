/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/asset/tests/HeldFile.h>
#include <api/interchange/Imported.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Node.h>
#include <api/interchange/Opacity.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Looks.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Attribute.h>
#include <api/material/Composition.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/material/tests/Required.h>
#include <api/material/Output.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Validate.h"

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Imported;
using v3d::interchange::MaterialTools;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Domain;
using v3d::interchange::test::channel;
using v3d::interchange::test::checkNode;
using v3d::interchange::test::checkSurface;
using v3d::interchange::test::colour;
using v3d::interchange::test::flag;
using v3d::interchange::test::from;
using v3d::interchange::test::image;
using v3d::interchange::test::Inputs;
using v3d::interchange::test::materialNamed;
using v3d::interchange::test::number;
using v3d::interchange::test::same;
using v3d::interchange::test::whole;
using v3d::material::Attribute;
using v3d::material::Composition;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::Type;
using v3d::material::test::required;
using Channel = Texture::Channel;

const char* const SRGB = "srgb_rec709_scene";

/** What a write gave: the file read back, its notes, and the images it asked to be composed. **/
struct Written {
    Imported read;
    std::vector<std::string> notes;
    std::vector<Composition> composed;
};

std::string path(const std::string& name) {
    return boost::filesystem::absolute("data/textures/" + name).generic_string();
}

std::string bytesOf(const std::string& file) {
    std::ifstream stream(file, std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

Material material(const std::string& name, const Inputs& inputs) {
    Material made = Material::make(name);
    required(made.surface).inputs = inputs;
    return made;
}

/** A square of two triangles, each in a slot of its own when there are two materials. **/
Mesh square(const std::string& name, const std::vector<std::size_t>& materials) {
    Mesh mesh;
    mesh.name = name;
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 2.0F, 0.0F }, { 0.0F, 2.0F, 0.0F } };
    mesh.counts = { 3, 3 };
    mesh.indices = { 0, 1, 2, 0, 2, 3 };
    mesh.uvs.push_back({ .name = "uv", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } } });
    mesh.uvs.push_back({ .name = "detail map", .domain = Domain::Point, .values = { { 0.0F, 0.0F }, { 2.0F, 0.0F }, { 2.0F, 2.0F }, { 0.0F, 2.0F } } });
    mesh.colors.push_back({ .name = "tint", .domain = Domain::Point, .values = std::vector<glm::vec4>(4, glm::vec4(0.1F, 0.2F, 0.3F, 1.0F)) });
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
        Node node;
        node.name = scene.meshes[index].name;
        node.mesh = index;
        scene.nodes.push_back(node);
    }
    return scene;
}

/**
 * Tools whose conversion doubles a colour of the working space, and whose images are a fixture's.
 **/
MaterialTools toolsFor(std::vector<Composition>* composed) {
    return { .materialx = V3D_MATERIALX_LIBRARIES,
        .convert = [](const glm::vec3& value, const std::string& space) -> std::expected<glm::vec3, v3d::type::Failure> { return space.empty() ? value * 2.0F : value; },
        .compose = [composed](const Composition& composition) -> std::expected<std::string, v3d::type::Failure> {
            composed->push_back(composition);
            return bytesOf(path("packed.png"));
        } };
}

/** Write a scene, check the stage with OpenUSD's validators, and read it back. **/
Written write(const Scene& scene, const std::string& name, double metresPerUnit = 1.0) {
    boost::filesystem::create_directories("written");
    Written made;
    const std::string file = "written/" + name;
    const auto notes = v3d::interchange::usd::write(scene, file, metresPerUnit, toolsFor(&made.composed));
    if (!notes) {
        throw std::runtime_error(notes.error().describe());
    }
    made.notes = *notes;
    v3d::interchange::usd::test::validate(file);
    const v3d::interchange::Read read = v3d::interchange::usd::read(file, V3D_MATERIALX_LIBRARIES);
    if (!read) {
        throw std::runtime_error(read.error().describe());
    }
    made.read = *read;
    return made;
}

/** Name an image there is wherever a scene names tiles, which networks.usda has none of. **/
void giveTiles(Scene* scene) {
    for (Material& each : scene->materials) {
        if (!each.surface) {
            continue;
        }
        for (auto& [name, input] : each.surface->inputs) {
            Texture* const texture = std::get_if<Texture>(&input);
            if (texture != nullptr && texture->file.contains("<UDIM>")) {
                texture->file = path("base.png");
            }
        }
    }
}

/** An input whose image is named by its file alone, since a stage written holds it elsewhere. **/
Input bare(Input input) {
    if (Texture* const texture = std::get_if<Texture>(&input)) {
        texture->file = boost::filesystem::path(texture->file).filename().string();
    } else if (Constant* const constant = std::get_if<Constant>(&input); constant != nullptr && constant->type == Type::Filename) {
        constant->value = boost::filesystem::path(std::get<std::string>(constant->value)).filename().string();
    }
    return input;
}

/**
 * Check that every material came back with the inputs and the pattern nodes it was written with.
 **/
void checkSame(const Imported& read, const Scene& scene) {
    BOOST_REQUIRE_EQUAL(read.scene.materials.size(), scene.materials.size());
    for (Material each : scene.materials) {
        // a mask is written in MaterialX's own node
        v3d::interchange::plainOpacity(&each);
        const Material& made = materialNamed(read, each.name);
        BOOST_CHECK_EQUAL(made.nodes.size(), each.nodes.size());
        for (const auto& [name, node] : each.nodes) {
            const auto found = made.nodes.find(name);
            BOOST_REQUIRE_MESSAGE(found != made.nodes.end(), each.name + " has no node " + name);
            BOOST_CHECK_EQUAL(found->second.definition, node.definition);
            for (const auto& [input, value] : node.inputs) {
                BOOST_CHECK_MESSAGE(same(bare(found->second.inputs.at(input)), bare(value)), each.name << "'s " << name << " has another " << input);
            }
        }
        for (const auto& [terminal, back] : { std::pair(&each.displacement, &made.displacement), std::pair(&each.volume, &made.volume) }) {
            BOOST_REQUIRE_EQUAL(terminal->has_value(), back->has_value());
            if (!terminal->has_value()) {
                continue;
            }
            BOOST_CHECK_EQUAL((*back)->definition, (*terminal)->definition);
            for (const auto& [input, value] : (*terminal)->inputs) {
                BOOST_CHECK_MESSAGE(same((*back)->inputs.at(input), bare(value)), each.name << " has another " << input);
            }
        }
        BOOST_REQUIRE_EQUAL(made.surface.has_value(), each.surface.has_value());
        if (each.surface) {
            Inputs expected;
            for (const auto& [name, input] : each.surface->inputs) {
                expected.emplace(name, bare(input));
            }
            checkSurface(read, each.name, expected);
        }
    }
}

/** A shader's input in a stage, by the paths of the shader and the name of the input. **/
template <typename T>
T valueOf(const pxr::UsdStageRefPtr& stage, const std::string& shader, const std::string& input) {
    T value{};
    const pxr::UsdShadeShader found(stage->GetPrimAtPath(pxr::SdfPath("/root/mtl/" + shader)));
    BOOST_REQUIRE_MESSAGE(found, "no shader is at " + shader);
    BOOST_CHECK_MESSAGE(found.GetInput(pxr::TfToken(input)).Get(&value), shader + " has no " + input);
    return value;
}

std::string boundTo(const pxr::UsdStageRefPtr& stage, const std::string& prim) {
    return pxr::UsdShadeMaterialBindingAPI(stage->GetPrimAtPath(pxr::SdfPath(prim))).ComputeBoundMaterial().GetPath().GetString();
}

/** Materials that together have an input of every kind on every terminal. **/
std::vector<Material> everyKind() {
    Texture base = image(path("base.png"), SRGB);
    base.uvs = "detail map";
    base.wrapU = Texture::Wrap::Mirror;
    base.wrapV = Texture::Wrap::Clamp;
    base.filter = Texture::Filter::Cubic;
    base.offset = glm::vec2(0.25F, 0.5F);
    base.rotation = 0.5F;
    base.uvScale = glm::vec2(2.0F, 3.0F);
    base.scale = glm::vec4(0.5F, 0.6F, 0.7F, 1.0F);
    base.bias = glm::vec4(0.1F, 0.0F, 0.2F, 0.0F);
    Texture bumps = image(path("bumps.png"), "data");
    bumps.normalScale = 0.5F;
    bumps.green = Texture::Green::Down;
    const std::string packed = path("packed.png");
    Material mapped = material("Mapped", { { "base_color", base }, { "base_metalness", channel(packed, Channel::Blue, { .scale = 0.5F, .bias = 0.25F }) },
        { "specular_roughness", channel(packed, Channel::Green) }, { "geometry_normal", bumps }, { "emission_color", image(path("glow.png"), SRGB) },
        { "emission_luminance", number(3.0F) }, { "geometry_opacity", channel(path("leaf.png"), Channel::Alpha) } });
    mapped.displacement = v3d::material::Shader{ .definition = "ND_displacement_float",
        .inputs = { { "displacement", channel(packed, Channel::Red) }, { "scale", number(0.5F) } } };
    Material mist = material("Mist", { { "base_color", colour(0.5F, 0.6F, 0.7F) }, { "transmission_weight", number(1.0F) } });
    mist.volume = v3d::material::Shader{ .definition = "ND_anisotropic_vdf", .inputs = { { "anisotropy", number(0.5F) } } };
    Material patterned = material("Patterned", { { "base_color", from("mix") } });
    patterned.nodes.emplace("mix", v3d::material::Node{ .definition = "ND_mix_color3",
        .inputs = { { "fg", colour(1.0F, 0.0F, 0.0F) }, { "bg", image(path("base.png"), SRGB) }, { "mix", from("noise") } } });
    patterned.nodes.emplace("noise", v3d::material::Node{ .definition = "ND_noise2d_float", .inputs = { { "amplitude", number(0.5F) } } });
    return { mapped, mist, patterned,
        material("Paint", { { "base_weight", number(0.5F) }, { "base_color", colour(0.1F, 0.2F, 0.3F, "lin_ap1_scene") }, { "specular_weight", number(0.5F) },
            { "coat_weight", number(0.8F) }, { "coat_color", colour(0.9F, 0.8F, 0.7F) }, { "coat_darkening", number(0.5F) }, { "fuzz_weight", number(0.2F) } }),
        material("Skin", { { "subsurface_weight", number(0.75F) }, { "subsurface_color", colour(0.8F, 0.4F, 0.2F) }, { "geometry_thin_walled", flag(true) },
            { "subsurface_radius", number(0.02F) }, { "thin_film_weight", number(0.3F) }, { "specular_ior", number(1.4F) } }) };
}

BOOST_AUTO_TEST_SUITE(usd_write_material_test)

/**
 * A material reads back as it was written, in a stage of each kind. Its lengths are in the stage's
 * unit, and read back in metres.
 **/
BOOST_AUTO_TEST_CASE(usd_every_kind_of_input_comes_back_test) {
    std::vector<Mesh> meshes;
    std::vector<Material> materials = everyKind();
    meshes.reserve(materials.size());
    for (std::size_t index = 0; index < materials.size(); index++) {
        meshes.push_back(square("square" + std::to_string(index), { index }));
    }
    Scene scene = sceneOf(std::move(materials), std::move(meshes));
    Scene expected = scene;
    // a stage names a UV set by its primvar
    std::get<Texture>(required(expected.materials[0].surface).inputs.at("base_color")).uvs = "detail_map";
    for (const std::string name : { "kinds.usda", "kinds.usdc", "kinds.usdz" }) {
        BOOST_TEST_CONTEXT(name) {
            const Written written = write(scene, name, 0.01);
            for (const std::string& note : written.notes) {
                BOOST_ERROR(note);
            }
            // a normal map whose green points down is turned for the preview, and one time is
            // enough
            BOOST_CHECK_EQUAL(written.composed.size(), 1U);
            checkSame(written.read, expected);
            BOOST_CHECK_EQUAL(written.read.scene.images.empty(), !name.ends_with("z"));
            BOOST_CHECK(written.read.notes.empty());
        }
    }
    BOOST_CHECK(bytesOf("written/kinds_textures/base.png") == bytesOf(path("base.png")));
}

/** What real exporters write comes back through the writer as it was read. **/
BOOST_AUTO_TEST_CASE(usd_fixtures_come_back_test) {
    for (const std::string name : { "materials.usda", "materials.usdz", "networks.usda" }) {
        BOOST_TEST_CONTEXT(name) {
            v3d::interchange::Read read = v3d::interchange::usd::read("data/" + name, V3D_MATERIALX_LIBRARIES);
            BOOST_REQUIRE(read.has_value());
            giveTiles(&read->scene);
            const Written written = write(read->scene, "again_" + name);
            checkSame(written.read, read->scene);
            for (const Node& node : read->scene.nodes) {
                const auto back = std::ranges::find(written.read.scene.nodes, node.name, &Node::name);
                BOOST_REQUIRE(back != written.read.scene.nodes.end());
                BOOST_REQUIRE_EQUAL(node.mesh.has_value(), back->mesh.has_value());
                if (node.mesh) {
                    const Mesh& before = read->scene.meshes[*node.mesh];
                    const Mesh& after = written.read.scene.meshes[*back->mesh];
                    BOOST_CHECK_MESSAGE(before.slots == after.slots, node.name << " has other slots");
                    BOOST_CHECK_MESSAGE(before.faceSlots == after.faceSlots, node.name << "'s faces are in other slots");
                }
            }
        }
    }
}

/**
 * A mask is a node of MaterialX's own and the preview's threshold, and is the same mask again. The
 * sheen of a texture that glTF's translation makes is written as the nodes it is made of.
 **/
BOOST_AUTO_TEST_CASE(usd_a_translation_is_written_in_materialxs_nodes_test) {
    Material leaf = material("Leaf", { { "geometry_opacity", from("glTF", "geometry_opacity_out") }, { "fuzz_weight", from("glTF", "fuzz_weight_out") },
        { "fuzz_color", image(path("glow.png"), SRGB) } });
    leaf.nodes.emplace("glTF", v3d::material::Node{ .definition = "ND_gltf_pbr_to_open_pbr_surface",
        .inputs = { { "alpha", channel(path("leaf.png"), Channel::Alpha) }, { "alpha_mode", whole(1) }, { "alpha_cutoff", number(0.25F) },
            { "sheen_color", image(path("glow.png"), SRGB) } } });
    const Written written = write(sceneOf({ leaf }, { square("square", { 0 }) }), "translated.usda");

    BOOST_CHECK(written.notes.empty());
    const Material& back = materialNamed(written.read, "Leaf");
    BOOST_CHECK(std::ranges::none_of(back.nodes, [](const auto& node) { return node.second.definition.ends_with("_to_open_pbr_surface"); }));
    BOOST_CHECK(std::holds_alternative<v3d::material::Output>(required(back.surface).inputs.at("fuzz_weight")));
    const v3d::interchange::Opacity opacity = v3d::interchange::opacityOf(back);
    BOOST_CHECK_CLOSE(required(opacity.cutoff), 0.25F, 0.001F);
    BOOST_CHECK(same(required(opacity.alpha), channel("leaf.png", Channel::Alpha)));
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/translated.usda");
    BOOST_CHECK_CLOSE(valueOf<float>(stage, "Leaf/Preview", "opacityThreshold"), 0.25F, 0.001F);
}

/**
 * A mesh of one material is bound to it, and one of several has a subset of its faces for each. A
 * mesh that several nodes hold is written once either way, and its materials are still the scene's.
 **/
BOOST_AUTO_TEST_CASE(usd_faces_are_bound_by_their_slots_test) {
    Mesh half = square("Half", { 0 });
    half.faceSlots = { Mesh::NO_SLOT, 0 };
    Scene scene = sceneOf({ material("Red", { { "base_color", colour(1.0F, 0.0F, 0.0F) } }), material("Blue", { { "base_color", colour(0.0F, 0.0F, 1.0F) } }) },
        { square("Whole", { 1 }), square("Pair", { 1, 0 }), half, square("Bare", {}), square("One", { 0 }), square("Both", { 1, 0 }) });
    for (const std::size_t mesh : { 4U, 5U }) {
        Node again;
        again.name = scene.meshes[mesh].name + "Again";
        again.mesh = mesh;
        scene.nodes.push_back(again);
    }
    const Written written = write(scene, "slots.usda");

    BOOST_CHECK(written.notes.empty());
    BOOST_CHECK(written.read.notes.empty());
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/slots.usda");
    BOOST_CHECK_EQUAL(boundTo(stage, "/root/Whole"), "/root/mtl/Blue");
    BOOST_CHECK_EQUAL(boundTo(stage, "/root/Pair"), "");
    BOOST_CHECK_EQUAL(boundTo(stage, "/root/Pair/Blue"), "/root/mtl/Blue");
    BOOST_CHECK_EQUAL(boundTo(stage, "/root/Pair/Red"), "/root/mtl/Red");
    BOOST_CHECK_EQUAL(boundTo(stage, "/root/One/One"), "/root/mtl/Red");
    BOOST_CHECK_EQUAL(boundTo(stage, "/Prototypes/Both/Both/Red"), "/Prototypes/Both/mtl/Red");

    BOOST_CHECK_EQUAL(written.read.scene.materials.size(), 2U);
    BOOST_CHECK_EQUAL(written.read.scene.meshes.size(), scene.meshes.size());
    using Faces = std::vector<std::int32_t>;
    const auto meshOf = [&written](const std::string& name) -> const Mesh& {
        const auto node = std::ranges::find(written.read.scene.nodes, name, &Node::name);
        return written.read.scene.meshes.at(required(node->mesh));
    };
    BOOST_CHECK(meshOf("Whole").faceSlots == Faces({ 0, 0 }));
    BOOST_CHECK(meshOf("Pair").faceSlots == Faces({ 0, 1 }));
    BOOST_CHECK(meshOf("Half").faceSlots == Faces({ Mesh::NO_SLOT, 0 }));
    BOOST_CHECK(meshOf("Bare").slots.empty());
    for (const std::string name : { "Both", "BothAgain" }) {
        const Mesh& both = meshOf(name);
        BOOST_CHECK(both.faceSlots == Faces({ 0, 1 }));
        BOOST_REQUIRE_EQUAL(both.slots.size(), 2U);
        BOOST_CHECK_EQUAL(both.slots[0].name, "Blue");
        BOOST_CHECK(both.slots[0].material == 1U);
        BOOST_CHECK(both.slots[1].material == 0U);
    }
}

/** UsdPreviewSurface has what it holds of the material, its colours in linear Rec. 709. **/
BOOST_AUTO_TEST_CASE(usd_a_preview_stands_for_the_surface_test) {
    std::vector<Material> materials = everyKind();
    materials.push_back(material("Working", { { "base_color", colour(0.1F, 0.2F, 0.3F, "") }, { "geometry_opacity", number(0.5F) } }));
    Texture linear = image(path("base.png"), "lin_ap1_scene");
    materials.push_back(material("Linear", { { "base_color", linear }, { "transmission_weight", number(0.25F) } }));
    std::vector<Mesh> meshes{ square("square", { 0 }) };
    const Written written = write(sceneOf(std::move(materials), std::move(meshes)), "preview.usda");

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/preview.usda");
    BOOST_REQUIRE(stage);
    const auto near = [](const pxr::GfVec3f& value, float red, float green, float blue) { return pxr::GfIsClose(value, pxr::GfVec3f(red, green, blue), 0.0001); };
    // the base's weight is in its colour, and the specular's lowers the index
    BOOST_CHECK(near(valueOf<pxr::GfVec3f>(stage, "Paint/Preview", "diffuseColor"), 0.05F, 0.1F, 0.15F));
    BOOST_CHECK_CLOSE(valueOf<float>(stage, "Paint/Preview", "ior"), 1.3294F, 0.1F);
    BOOST_CHECK_CLOSE(valueOf<float>(stage, "Paint/Preview", "clearcoat"), 0.8F, 0.001F);
    BOOST_CHECK(near(valueOf<pxr::GfVec3f>(stage, "Skin/Preview", "diffuseColor"), 0.8F, 0.5F, 0.35F));
    BOOST_CHECK(near(valueOf<pxr::GfVec3f>(stage, "Working/Preview", "diffuseColor"), 0.2F, 0.4F, 0.6F));
    BOOST_CHECK_EQUAL(valueOf<pxr::TfToken>(stage, "Working/Preview", "opacityMode").GetString(), "presence");
    BOOST_CHECK_CLOSE(valueOf<float>(stage, "Linear/Preview", "opacity"), 0.75F, 0.001F);

    BOOST_CHECK_EQUAL(valueOf<pxr::SdfAssetPath>(stage, "Mapped/diffuseColor_texture", "file").GetAssetPath(), "./preview_textures/base.png");
    BOOST_CHECK_EQUAL(valueOf<pxr::TfToken>(stage, "Mapped/diffuseColor_texture", "sourceColorSpace").GetString(), "sRGB");
    BOOST_CHECK_EQUAL(valueOf<std::string>(stage, "Mapped/diffuseColor_uvs", "varname"), "detail_map");
    BOOST_CHECK_EQUAL(valueOf<std::string>(stage, "Mapped/metallic_uvs", "varname"), "st");
    BOOST_CHECK_EQUAL(valueOf<pxr::SdfAssetPath>(stage, "Mapped/normal_texture", "file").GetAssetPath(), "./preview_textures/Mapped_normal.png");
    const pxr::UsdShadeMaterial mapped(stage->GetPrimAtPath(pxr::SdfPath("/root/mtl/Mapped")));
    BOOST_CHECK(mapped.ComputeDisplacementSource().GetPath() == pxr::SdfPath("/root/mtl/Mapped/Preview"));
    BOOST_CHECK(mapped.ComputeSurfaceSource(pxr::TfToken("mtlx")).GetPath() == pxr::SdfPath("/root/mtl/Mapped/SR_Mapped"));

    // an image in a space the preview cannot say is made one in sRGB, and the network names it as
    // it is
    BOOST_CHECK_EQUAL(valueOf<pxr::SdfAssetPath>(stage, "Linear/diffuseColor_texture", "file").GetAssetPath(), "./preview_textures/Linear_diffuseColor.png");
    BOOST_CHECK(std::ranges::any_of(written.composed, [](const Composition& each) { return each.colour && each.colour->colourSpace == "lin_ap1_scene"; }));
    checkSurface(written.read, "Linear", { { "base_color", bare(linear) }, { "transmission_weight", number(0.25F) } });
    checkSurface(written.read, "Working", { { "base_color", colour(0.2F, 0.4F, 0.6F) }, { "geometry_opacity", number(0.5F) } });
}

/** A material reads each attribute by the primvar it is on the meshes that wear it. **/
BOOST_AUTO_TEST_CASE(usd_attributes_are_read_by_their_primvars_test) {
    Mesh other = square("other", { 1 });
    other.colors.insert(other.colors.begin(), { .name = "first", .domain = Domain::Point, .values = std::vector<glm::vec4>(4, glm::vec4(1.0F)) });
    Material pattern = material("Pattern", { { "base_color", from("read") } });
    pattern.nodes.emplace("read", v3d::material::Node{ .definition = "ND_mix_color3", .inputs = { { "bg", Attribute{ .name = "tint" } } } });
    const Inputs tinted{ { "base_color", Attribute{ .name = "tint" } } };
    const Scene scene = sceneOf({ material("Tinted", tinted), material("Second", tinted), material("Shared", tinted), pattern },
        { square("one", { 0 }), other, square("two", { 2 }), other, square("three", { 3 }) });
    Scene shared = scene;
    shared.meshes[3].name = "both";
    shared.nodes[3].name = "both";
    shared.meshes[3].slots[0].material = 2U;
    const Written written = write(shared, "attributes_read.usda");

    BOOST_REQUIRE_EQUAL(written.notes.size(), 1U);
    BOOST_CHECK(written.notes[0].starts_with("material Shared reads tint, which is not the same primvar"));
    checkSurface(written.read, "Tinted", { { "base_color", Attribute{ .name = "displayColor" } } });
    checkSurface(written.read, "Second", { { "base_color", Attribute{ .name = "tint" } } });
    checkNode(written.read, "Pattern", "read", { .definition = "ND_mix_color3", .inputs = { { "bg", Attribute{ .name = "displayColor" } } } });
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/attributes_read.usda");
    BOOST_CHECK_EQUAL(valueOf<std::string>(stage, "Tinted/diffuseColor_primvar", "varname"), "displayColor");
}

/**
 * Every image goes in the folder beside the stage: each tile of a set, one within the scene, and
 * two of one name apart. One the folder holds already is read before it is replaced. An image that
 * is not there is named where it is, with a note.
 **/
BOOST_AUTO_TEST_CASE(usd_images_go_beside_the_stage_test) {
    namespace fs = boost::filesystem;
    fs::remove_all("written/images_textures");
    fs::create_directories("written/images_textures");
    fs::create_directories("written/sources");
    fs::copy_file(path("glow.png"), "written/images_textures/base.png");
    fs::copy_file(path("base.png"), "written/sources/tile.1001.png", fs::copy_options::overwrite_existing);
    fs::copy_file(path("glow.png"), "written/sources/tile.1002.png", fs::copy_options::overwrite_existing);
    Scene scene = sceneOf({ material("Tiled", { { "base_color", image(fs::absolute("written/sources/tile.<UDIM>.png").generic_string(), SRGB) } }),
                              material("Base", { { "base_color", image(path("base.png"), SRGB) } }),
                              material("Glow", { { "base_color", image(fs::absolute("written/images_textures/base.png").generic_string(), SRGB) } }),
                              material("Within", { { "base_color", image("within.png", SRGB) } }), material("Gone", { { "base_color", image("C:/gone/gone.png", SRGB) } }) },
        { square("square", { 0 }) });
    scene.images.push_back({ .name = "within.png", .bytes = bytesOf(path("leaf.png")) });
    std::vector<Composition> composed;
    const auto notes = v3d::interchange::usd::write(scene, "written/images.usda", 1.0, toolsFor(&composed));

    BOOST_REQUIRE(notes.has_value());
    BOOST_REQUIRE_EQUAL(notes->size(), 1U);
    BOOST_CHECK_EQUAL(notes->front(), "the image C:/gone/gone.png cannot be read, and is named where it is");
    BOOST_CHECK(composed.empty());
    const std::string folder = "written/images_textures/";
    BOOST_CHECK(bytesOf(folder + "tile.1001.png") == bytesOf(path("base.png")));
    BOOST_CHECK(bytesOf(folder + "tile.1002.png") == bytesOf(path("glow.png")));
    BOOST_CHECK(bytesOf(folder + "base.png") == bytesOf(path("base.png")));
    BOOST_CHECK(bytesOf(folder + "base_1.png") == bytesOf(path("glow.png")));
    BOOST_CHECK(bytesOf(folder + "within.png") == bytesOf(path("leaf.png")));
    const v3d::interchange::Read read = v3d::interchange::usd::read("written/images.usda", V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read.has_value());
    checkSurface(*read, "Tiled", { { "base_color", image("tile.<UDIM>.png", SRGB) } });
    // nothing is left of the folder the images were first put in
    const auto left = [](const fs::directory_entry& each) { return each.path().filename().string().starts_with("images_textures."); };
    BOOST_CHECK(std::none_of(fs::directory_iterator("written"), fs::directory_iterator(), left));
}

/** An image another program holds open for a moment is replaced once that program closes it. **/
BOOST_AUTO_TEST_CASE(usd_an_image_held_for_a_moment_is_replaced_test) {
    const Scene scene = sceneOf({ material("Base", { { "base_color", image(path("base.png"), SRGB) } }) }, { square("square", { 0 }) });
    std::vector<Composition> composed;
    // the first write loads OpenUSD's plugins, which can take longer than the file is held
    BOOST_REQUIRE(v3d::interchange::usd::write(scene, "written/held.usda", 1.0, toolsFor(&composed)).has_value());
    BOOST_REQUIRE(v3d::asset::writeFile("written/held_textures/base.png", bytesOf(path("glow.png"))).has_value());
    {
        const v3d::asset::test::HeldFile held("written/held_textures/base.png", std::chrono::milliseconds(500));
        const auto notes = v3d::interchange::usd::write(scene, "written/held.usda", 1.0, toolsFor(&composed));
        BOOST_REQUIRE_MESSAGE(notes.has_value(), (notes ? std::string() : notes.error().reason));
    }
    BOOST_CHECK(bytesOf("written/held_textures/base.png") == bytesOf(path("base.png")));
}

/** A package holds a PNG in place of an image of a kind it cannot hold, and a stage the image. **/
BOOST_AUTO_TEST_CASE(usd_a_package_holds_no_other_kind_of_image_test) {
    boost::filesystem::create_directories("written/sources");
    boost::filesystem::copy_file(path("base.png"), "written/sources/paint.tif", boost::filesystem::copy_options::overwrite_existing);
    const std::string source = boost::filesystem::absolute("written/sources/paint.tif").generic_string();
    const Scene scene = sceneOf({ material("Paint", { { "base_color", image(source, "lin_ap1_scene") } }) }, { square("square", { 0 }) });

    const Written packed = write(scene, "paint.usdz");
    checkSurface(packed.read, "Paint", { { "base_color", image("paint.png", SRGB) } });
    BOOST_CHECK_EQUAL(packed.read.scene.images.size(), 1U);

    std::vector<Composition> composed;
    BOOST_REQUIRE(v3d::interchange::usd::write(scene, "written/paint.usda", 1.0, toolsFor(&composed)).has_value());
    const v3d::interchange::Read read = v3d::interchange::usd::read("written/paint.usda", V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read.has_value());
    checkSurface(*read, "Paint", { { "base_color", image("paint.tif", "lin_ap1_scene") } });
}

/** Without MaterialX's libraries each surface is still written for tools that read the preview. **/
BOOST_AUTO_TEST_CASE(usd_a_stage_with_no_libraries_holds_previews_test) {
    const Scene scene = sceneOf({ material("Red", { { "base_color", colour(1.0F, 0.0F, 0.0F) }, { "coat_color", colour(0.5F, 0.5F, 0.5F) } }) }, { square("square", { 0 }) });
    boost::filesystem::create_directories("written");
    const auto notes = v3d::interchange::usd::write(scene, "written/previews.usda");

    BOOST_REQUIRE(notes.has_value());
    BOOST_REQUIRE_EQUAL(notes->size(), 1U);
    BOOST_CHECK(notes->front().starts_with("the materials are written as UsdPreviewSurface alone"));
    v3d::interchange::usd::test::validate("written/previews.usda");
    const v3d::interchange::Read read = v3d::interchange::usd::read("written/previews.usda", V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE(read.has_value());
    const Inputs& inputs = required(materialNamed(*read, "Red").surface).inputs;
    BOOST_CHECK(same(inputs.at("base_color"), colour(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK(!inputs.contains("coat_color"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
