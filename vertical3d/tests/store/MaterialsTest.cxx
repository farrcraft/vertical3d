/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <expected>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::store::scenes {
namespace {

using v3d::material::Constant;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::Type;
using v3d::material::test::required;

/**
 * A texture with nothing at its default.
 **/
Texture everyField() {
    Texture texture;
    texture.file = "assets/rust \"old\".<UDIM>.exr";
    texture.colourSpace = "lin_ap1_scene";
    texture.uvs = "detail";
    texture.wrapU = Texture::Wrap::Clamp;
    texture.wrapV = Texture::Wrap::Mirror;
    texture.filter = Texture::Filter::Cubic;
    texture.offset = glm::vec2(0.1F, -0.2F);
    texture.rotation = 0.7F;
    texture.uvScale = glm::vec2(3.0F, 1.0F / 3.0F);
    texture.channel = Texture::Channel::Alpha;
    texture.scale = glm::vec4(0.1F, 0.2F, 0.3F, 0.4F);
    texture.bias = glm::vec4(0.5F, 0.6F, 0.7F, 0.8F);
    texture.normalScale = 1.3F;
    texture.green = Texture::Green::Down;
    return texture;
}

/**
 * A material with every kind of input, and a constant of every type, over all three terminals and
 * two nodes.
 **/
Material everyInput() {
    Material material = Material::make("Every input");
    required(material.surface).inputs["base_color"] = Constant{ .type = Type::Color3, .value = glm::vec3(0.1F, 1.0F / 3.0F, 1e-30F), .colourSpace = "srgb_rec709_scene" };
    required(material.surface).inputs["specular_roughness"] = everyField();
    required(material.surface).inputs["base_weight"] = v3d::material::Attribute{ .name = "wear" };
    required(material.surface).inputs["coat_weight"] = v3d::material::Output{ .node = "noise", .output = "out" };
    required(material.surface).inputs["geometry_thin_walled"] = Constant{ .type = Type::Boolean, .value = true };
    material.displacement = v3d::material::Shader{ .definition = "ND_displacement_float", .version = "1.0" };
    material.volume = v3d::material::Shader{ .definition = "ND_volume", .version = "" };
    v3d::material::Node noise{ .definition = "ND_noise3d_float" };
    noise.inputs["float"] = Constant{ .type = Type::Float, .value = std::numeric_limits<float>::max() };
    noise.inputs["integer"] = Constant{ .type = Type::Integer, .value = std::numeric_limits<int>::min() };
    noise.inputs["color4"] = Constant{ .type = Type::Color4, .value = glm::vec4(0.1F, 0.2F, 0.3F, 0.4F) };
    noise.inputs["vector2"] = Constant{ .type = Type::Vector2, .value = glm::vec2(-0.1F, 7.0F) };
    noise.inputs["vector3"] = Constant{ .type = Type::Vector3, .value = glm::vec3(1.0F, 2.0F, 3.0F) };
    noise.inputs["vector4"] = Constant{ .type = Type::Vector4, .value = glm::vec4(4.0F, 3.0F, 2.0F, 1.0F) };
    noise.inputs["string"] = Constant{ .type = Type::String, .value = std::string("periodic") };
    noise.inputs["filename"] = Constant{ .type = Type::Filename, .value = std::string("C:\\looks\\a.png") };
    material.nodes["noise"] = noise;
    material.nodes["empty"] = v3d::material::Node{ .definition = "ND_position_vector3" };
    return material;
}

/**
 * A scene of one bare material, Gold, and one with every input.
 **/
void fill(v3d::editor::scene::Scene* scene) {
    scene->add(everyInput());
    scene->add(Material::make("Gold"));
}

/**
 * Every kind of input reads back exactly, with the material's id and name, though no item uses
 * the material.
 **/
BOOST_AUTO_TEST_CASE(store_materials_round_trip_test) {
    const Scratch scratch("materials");
    v3d::editor::scene::Scene written;
    fill(&written);
    v3d::editor::store::Scene store(logger());
    const std::expected<void, v3d::type::Failure> wrote = store.write(scratch.path(), written);
    BOOST_REQUIRE_MESSAGE(wrote.has_value(), (wrote.has_value() ? std::string() : wrote.error().reason));
    BOOST_CHECK_EQUAL(store.written().materials, 2U);

    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene read;
    const std::expected<void, v3d::type::Failure> understood = reader.read(scratch.path(), &read);
    BOOST_REQUIRE_MESSAGE(understood.has_value(), (understood.has_value() ? std::string() : understood.error().reason));
    BOOST_REQUIRE_EQUAL(read.materials().size(), 2U);
    BOOST_CHECK(*read.materials()[0] == *written.materials()[0]);
    BOOST_CHECK(*read.materials()[1] == *written.materials()[1]);

    // a read drops the materials the scene held
    v3d::editor::scene::Scene other;
    other.add(Material::make("Chrome"));
    BOOST_REQUIRE(reader.read(scratch.path(), &other).has_value());
    BOOST_CHECK_EQUAL(other.materials().size(), 2U);
    BOOST_CHECK(!other.materialNamed("Chrome"));
}

/**
 * A save writes only the materials that changed, under their ids, and deletes the row of one the
 * scene no longer holds. One changed and changed back is not written.
 **/
BOOST_AUTO_TEST_CASE(store_writes_only_changed_materials_test) {
    const Scratch scratch("materials_changed");
    v3d::editor::scene::Scene written;
    fill(&written);
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(scratch.path(), written).has_value());

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().materials, 0U);

    const Material gold = *scene.materialNamed("Gold");
    Material renamed = gold;
    renamed.name = "Brass";
    scene.replace(renamed);
    scene.replace(gold);
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().materials, 0U);

    scene.replace(renamed);
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().materials, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials WHERE name = 'Brass' AND id = '" + gold.id.text() + "'"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials"), 2);

    BOOST_CHECK(scene.remove(gold.id));
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().materials, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials"), 1);

    // a write over a document another store wrote leaves none of its materials
    v3d::editor::store::Scene over(logger());
    BOOST_REQUIRE(over.write(scratch.path(), *everyKind()).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials"), 0);
}

/**
 * Two rows of one name read with a number after the later one, which the next save writes.
 **/
BOOST_AUTO_TEST_CASE(store_renames_a_material_of_a_taken_name_test) {
    const Scratch scratch("materials_names");
    v3d::editor::scene::Scene written;
    written.add(Material::make("Gold"));
    written.add(Material::make("Paint"));
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(scratch.path(), written).has_value());
    alter(scratch, "UPDATE materials SET name = 'Gold'");

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE_EQUAL(scene.materials().size(), 2U);
    BOOST_CHECK_EQUAL(scene.materials()[0]->name, "Gold");
    BOOST_CHECK_EQUAL(scene.materials()[1]->name, "Gold.001");
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().materials, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials WHERE name = 'Gold.001'"), 1);
}

/**
 * A material that would not read back is refused by name, and the document stays as it was.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_material_it_could_not_read_test) {
    const Scratch scratch("materials_unsound");
    v3d::editor::scene::Scene scene;
    const Material gold = Material::make("Gold");
    scene.add(gold);
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());

    const std::vector<Constant> unsound = {
        { .type = Type::Float, .value = std::numeric_limits<float>::infinity() },
        { .type = Type::Color3, .value = 1.0F },
    };
    for (const Constant& constant : unsound) {
        Material broken = gold;
        required(broken.surface).inputs["base_weight"] = constant;
        scene.replace(broken);
        const std::expected<void, v3d::type::Failure> wrote = store.write(scratch.path(), scene);
        BOOST_REQUIRE(!wrote.has_value());
        BOOST_CHECK_MESSAGE(wrote.error().reason.find("material Gold") != std::string::npos, wrote.error().reason);
        v3d::editor::scene::Scene read;
        v3d::editor::store::Scene reader(logger());
        BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
        BOOST_CHECK(*read.material(gold.id) == gold);
    }
}

/**
 * A material this build cannot read refuses the whole document, and says what is wrong with it.
 **/
BOOST_AUTO_TEST_CASE(store_says_why_a_material_cannot_be_read_test) {
    const std::string set = "UPDATE materials SET payload = json_set(payload, ";
    const std::string every = ") WHERE name = 'Every input'";
    const std::map<std::string, std::string> damages = {
        { "written by a later build", "UPDATE materials SET type_version = 2" },
        { "no version this build can read", "UPDATE materials SET type_version = 0" },
        { "not a UUID in lower case", "UPDATE materials SET id = '00000000-0000-0000-0000-000000000000' WHERE name = 'Gold'" },
        { "Gold: its id is not a UUID", "UPDATE materials SET id = 'gold' WHERE name = 'Gold'" },
        { "its payload is not an object", "UPDATE materials SET payload = '[]'" },
        { "its payload has no nodes", "UPDATE materials SET payload = json_remove(payload, '$.nodes')" },
        { "a field its version does not define", set + "'$.light', 1" + every },
        { "its volume is not a shader", set + "'$.volume', 1" + every },
        { "surface: its definition is not a name", set + "'$.surface.definition', 1" + every },
        { "surface: its inputs are not an object", set + "'$.surface.inputs', 1" + every },
        { "input base_color: its value is not of type color3", set + "'$.surface.inputs.base_color.constant.value', json('[1, 2]')" + every },
        { "input base_color: its type is not one", set + "'$.surface.inputs.base_color.constant.type', 'matrix33'" + every },
        { "node noise input integer: its value is not of type integer", set + "'$.nodes.noise.inputs.integer.constant.value', 3000000000" + every },
        { "its texture's wrap", set + "'$.surface.inputs.specular_roughness.texture.wrap_u', 'spiral'" + every },
        { "a number of its texture", set + "'$.surface.inputs.specular_roughness.texture.scale', 1" + every },
        { "it is not fed by one thing", set + "'$.surface.inputs.base_weight', json('{}')" + every },
        { "it is fed by light", set + "'$.surface.inputs.base_weight', json('{\"light\": {}}')" + every },
        { "its attribute has no name", set + "'$.surface.inputs.base_weight.attribute', json('{}')" + every },
        { "does not name a node", set + "'$.surface.inputs.coat_weight.output', json('{}')" + every },
        { "node noise is not an object", set + "'$.nodes.noise', 1" + every },
    };
    for (const auto& [reason, sql] : damages) {
        BOOST_TEST_CONTEXT(reason) {
            const Scratch scratch("materials_damaged");
            v3d::editor::scene::Scene written;
            fill(&written);
            v3d::editor::store::Scene store(logger());
            BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
            alter(scratch, sql);

            v3d::editor::scene::Scene scene;
            scene.add(Material::make("Kept"));
            const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
            BOOST_REQUIRE(!read.has_value());
            BOOST_CHECK_MESSAGE(read.error().reason.find(reason) != std::string::npos, read.error().reason);
            BOOST_REQUIRE_EQUAL(scene.materials().size(), 1U);
            BOOST_CHECK_EQUAL(scene.materials()[0]->name, "Kept");
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
