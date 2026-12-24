/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/brep/BRep.h>
#include <api/event/Commands.h>
#include <api/image/Image.h>
#include <api/image/production/Encode.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/MaterialCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/src/store/codec/MaterialCodec.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>

#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/algorithm/string/replace.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::item::Mesh;
using v3d::editor::script::Journal;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Texture;

/**
 * A command and what it is given.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * The material commands, in a table and bound into a runtime, over a document holding a cube. Its
 * project is in the temporary directory, and is removed before and after the case.
 **/
struct Desk {
    explicit Desk(const std::string& name) :
        table(&commands, []() {}),
        scripting(&table),
        project(boost::filesystem::temp_directory_path() / ("v3d_material_commands_" + name)),
        materials({ .reporter = reporter, .tools = tools, .document = document }) {
        boost::filesystem::remove_all(project);
        boost::filesystem::create_directories(project);
        materials.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, project);
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), reporter.logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), reporter.logger);
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
    }

    Desk() : Desk("one") {
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Why a command refused, which its notice said, or nothing when it did not. **/
    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        if (ran) {
            return "";
        }
        const Journal::Entry& last = table.journal()->entries().back();
        BOOST_CHECK(last.kind == Journal::Kind::Refused);
        BOOST_CHECK_EQUAL(last.text, ran.error().reason);
        return ran.error().reason;
    }

    boost::shared_ptr<Mesh> cube() const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named("Cube"));
        if (!found) {
            throw std::runtime_error("the scene has no cube");
        }
        return found;
    }

    v3d::material::Material material(const std::string& name) const {
        const boost::shared_ptr<const v3d::material::Material> held = document->scene()->materialNamed(name);
        if (!held) {
            throw std::runtime_error("the scene has no material " + name);
        }
        return *held;
    }

    /** What feeds an input of a material's surface. **/
    Input surface(const std::string& name, const std::string& input) const {
        return v3d::material::test::required(material(name).surface).inputs.at(input);
    }

    /** A constant's value on a pattern node of the material Stone. **/
    v3d::material::Value constant(const std::string& node, const std::string& input) const {
        return std::get<Constant>(material("Stone").nodes.at(node).inputs.at(input)).value;
    }

    /** The name of the material a face of the cube wears, or nothing. **/
    std::string worn(unsigned int face) const {
        const boost::shared_ptr<const v3d::material::Material> held = document->scene()->material(cube()->worn(face));
        return held ? held->name : "";
    }

    /** Write a small image into the project. **/
    void image(const std::string& name) const {
        const v3d::image::Image made(glm::uvec2(2U), v3d::image::Image::Format::RGB, v3d::image::Image::ChannelType::Integer8);
        const v3d::image::Encoded bytes = v3d::image::production::encode(made, "png", "");
        boost::filesystem::create_directories((project / name).parent_path());
        if (!bytes || !v3d::asset::writeFile(project / name, *bytes)) {
            throw std::runtime_error("an image the case needs was not written");
        }
    }

    /**
     * The scene's materials and what each face of the cube wears, by names, with the project's
     * directory left out.
     **/
    std::string look() const {
        std::string made;
        for (const boost::shared_ptr<const v3d::material::Material>& each : document->scene()->materials()) {
            made += each->name + " " + boost::json::serialize(v3d::editor::store::codec::MaterialCodec::encode(*each)) + "\n";
        }
        for (const std::string& slot : cube()->geometry()->slots()) {
            made += "slot " + slot + "\n";
        }
        for (unsigned int face = 0; face < cube()->geometry()->faceCount(); face++) {
            made += "face " + worn(face) + "\n";
        }
        boost::algorithm::replace_all(made, project.generic_string(), "PROJECT");
        return made;
    }

    /** Undo everything, and @return what the history called each change, the latest first. **/
    std::vector<std::string> undone() const {
        std::vector<std::string> names;
        while (const boost::shared_ptr<v3d::editor::command::Command> command = document->history()->undo()) {
            names.push_back(command->name());
        }
        return names;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    boost::filesystem::path project;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::MaterialCommands materials;
};

/**
 * Every material command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    return {
        { "material::create", { { "name", "Paint" } } },
        { "material::duplicate", { { "material", "Paint" } } },
        { "material::rename", { { "material", "Paint.001" }, { "name", "Stone" } } },
        { "material::create", { { "name", "Spare" } } },
        { "material::remove", { { "material", "Spare" } } },
        { "material::set", { { "material", "Paint" }, { "input", "base_color" }, { "color", { 0.5, 0.25, 0.125 } } } },
        { "material::set", { { "material", "Paint" }, { "input", "coat_weight" }, { "value", 1 } } },
        { "material::set", { { "material", "Paint" }, { "input", "base_weight" }, { "attribute", "wear" } } },
        { "material::set_texture", { { "material", "Paint" }, { "input", "specular_roughness" }, { "file", "rough.png" }, { "channel", "green" } } },
        { "material::clear", { { "material", "Paint" }, { "input", "coat_weight" } } },
        { "material::add_node", { { "material", "Stone" }, { "definition", "ND_fractal3d_float" }, { "name", "grain" } } },
        { "material::add_node", { { "material", "Stone" }, { "definition", "ND_constant_float" }, { "name", "spare" } } },
        { "material::rename_node", { { "material", "Stone" }, { "node", "grain" }, { "name", "bumps" } } },
        { "material::move_node", { { "material", "Stone" }, { "node", "bumps" }, { "position", { -2, 1.5 } } } },
        { "material::link", { { "material", "Stone" }, { "from", "bumps" }, { "input", "base_weight" } } },
        { "material::remove_node", { { "material", "Stone" }, { "node", "spare" } } },
        { "material::assign", { { "items", { "Cube" } }, { "material", "Paint" } } },
        { "material::assign_faces", { { "parts", { "Cube.f[0:1]" } }, { "material", "Stone" } } },
        { "material::rename_slot", { { "item", "Cube" }, { "slot", "Stone" }, { "name", "Panel" } } },
        { "material::remove_slot", { { "item", "Cube" }, { "slot", "Paint" } } },
        { "material::read_textures", { { "file", "robot" }, { "items", { "Cube" } } } } };
}

BOOST_AUTO_TEST_SUITE(material_commands_test)

/**
 * Every material command makes the same scene and the same history from the command table and from
 * a script. Each is one change, and undoing them all leaves no material.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_look) {
    Desk ran("table");
    Desk scripted("script");
    std::map<std::string, bool> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        left[name] = true;
    }
    for (const Desk* const desk : { &ran, &scripted }) {
        desk->image("robot/Robot_BaseColor.png");
        desk->image("robot/Robot_Normal.png");
    }
    const std::size_t depth = ran.document->history()->undoDepth();
    std::size_t changes = 0;
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name) {
            left.erase(name);
            changes++;
            ran.run(name, given);
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth + changes);
            // the line the journal lists for a run is what a script writes to run it again
            scripted.scripting.line(v3d::editor::script::line(name, ran.table.scripted().at(name), given));
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
        }
    }
    BOOST_CHECK_EQUAL(left.size(), 0U);
    const std::vector<std::string> names = ran.undone();
    BOOST_TEST(scripted.undone() == names, boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(names.size(), depth + changes);
    BOOST_CHECK(ran.document->scene()->materials().empty());
}

/**
 * An input of each type is set by the argument that suits it. A file is read from the project's
 * directory, and a vector or a colour has as many numbers as its type.
 **/
BOOST_FIXTURE_TEST_CASE(an_input_of_each_type_is_set, Desk) {
    run("material::create", { { "name", "Stone" } });
    for (const char* const type : { "boolean", "integer", "vector2", "vector3", "vector4", "color4", "string" }) {
        run("material::add_node", { { "material", "Stone" }, { "definition", "ND_constant_" + std::string(type) }, { "name", type } });
    }
    run("material::add_node", { { "material", "Stone" }, { "definition", "ND_image_color3" }, { "name", "picture" } });
    const auto set = [this](const char* node, const char* argument, const boost::json::value& value) {
        run("material::set", { { "material", "Stone" }, { "node", node }, { "input", "value" }, { argument, value } });
    };
    set("boolean", "on", true);
    set("integer", "value", 3);
    set("vector2", "vector", { 1, 2 });
    set("vector3", "vector", { 1, 2, 3 });
    set("vector4", "vector", { 1, 2, 3, 4 });
    set("color4", "color", { 0.5, 0.25, 0.125, 1 });
    set("string", "text", "brick");
    run("material::set", { { "material", "Stone" }, { "node", "picture" }, { "input", "file" }, { "file", "images/wall.png" }, { "space", "srgb_rec709_scene" } });
    run("material::set", { { "material", "Stone" }, { "input", "geometry_thin_walled" }, { "on", true } });

    BOOST_CHECK(std::get<bool>(constant("boolean", "value")));
    BOOST_CHECK_EQUAL(std::get<int>(constant("integer", "value")), 3);
    BOOST_CHECK(std::get<glm::vec2>(constant("vector2", "value")) == glm::vec2(1.0F, 2.0F));
    BOOST_CHECK(std::get<glm::vec3>(constant("vector3", "value")) == glm::vec3(1.0F, 2.0F, 3.0F));
    BOOST_CHECK(std::get<glm::vec4>(constant("vector4", "value")) == glm::vec4(1.0F, 2.0F, 3.0F, 4.0F));
    BOOST_CHECK(std::get<glm::vec4>(constant("color4", "value")) == glm::vec4(0.5F, 0.25F, 0.125F, 1.0F));
    BOOST_CHECK_EQUAL(std::get<std::string>(constant("string", "value")), "brick");
    BOOST_CHECK_EQUAL(std::get<std::string>(constant("picture", "file")), (project / "images/wall.png").generic_string());
    BOOST_CHECK_EQUAL(std::get<Constant>(material("Stone").nodes.at("picture").inputs.at("file")).colourSpace, "srgb_rec709_scene");
    BOOST_CHECK(std::get<bool>(std::get<Constant>(surface("Stone", "geometry_thin_walled")).value));
}

/**
 * A value that does not suit its input is refused, and so are two values, a value past the input's
 * range, and an attribute on an input that is one value over the surface. Nothing changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_value_that_does_not_suit_is_refused, Desk) {
    run("material::create", { { "name", "Paint" } });
    const std::size_t depth = document->history()->undoDepth();
    const auto set = [this](const char* input, const char* argument, const boost::json::value& value) {
        return refused("material::set", { { "material", "Paint" }, { "input", input }, { argument, value } });
    };
    BOOST_CHECK_EQUAL(set("base_color", "value", 1), "set: base_color takes a color of three numbers, given as color");
    BOOST_CHECK_EQUAL(set("base_color", "color", { 1, 0 }), "set: base_color takes a color of three numbers, given as color");
    BOOST_CHECK_EQUAL(set("base_weight", "on", true), "set: base_weight takes a number, given as value");
    BOOST_CHECK_EQUAL(set("geometry_thin_walled", "attribute", "thin"), "set: geometry_thin_walled takes no attribute");
    BOOST_CHECK_EQUAL(set("base_weight", "attribute", ""), "set: an attribute is named");
    BOOST_CHECK_EQUAL(set("shine", "value", 1), "set: the surface has no input called shine");
    BOOST_CHECK(!set("base_weight", "value", 7).empty());
    BOOST_CHECK_EQUAL(refused("material::set", { { "material", "Paint" }, { "input", "base_weight" }, { "value", 1 }, { "attribute", "wear" } }),
        "set: one of value, color, vector, text, file, on and attribute is given");
    BOOST_CHECK_EQUAL(refused("material::set", { { "material", "Paint" }, { "terminal", "displacement" }, { "input", "scale" }, { "value", 1 } }),
        "set: material Paint has no displacement");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * A texture takes every setting by name, with its rotation in degrees and its file read from the
 * project's directory. Setting it again keeps what is left out.
 **/
BOOST_FIXTURE_TEST_CASE(a_texture_is_set_and_changed, Desk) {
    run("material::create", { { "name", "Paint" } });
    run("material::set_texture", { { "material", "Paint" }, { "input", "base_color" }, { "file", "images/wall.<UDIM>.png" }, { "space", "srgb_rec709_scene" },
        { "uvs", "second" }, { "wrap_u", "clamp" }, { "wrap_v", "mirror" }, { "filter", "cubic" }, { "offset", { 0.5, 0.25 } }, { "rotation", 90 },
        { "uv_scale", { 2, 3 } }, { "scale", { 0.5, 0.25, 0.125 } }, { "bias", { 0.1, 0.2 } } });
    const Texture whole{ .file = (project / "images/wall.<UDIM>.png").generic_string(), .colourSpace = "srgb_rec709_scene", .uvs = "second",
        .wrapU = Texture::Wrap::Clamp, .wrapV = Texture::Wrap::Mirror, .filter = Texture::Filter::Cubic, .offset = glm::vec2(0.5F, 0.25F),
        .rotation = glm::radians(90.0F), .uvScale = glm::vec2(2.0F, 3.0F), .scale = glm::vec4(0.5F, 0.25F, 0.125F, 1.0F),
        .bias = glm::vec4(0.1F, 0.2F, 0.0F, 0.0F) };
    BOOST_CHECK(std::get<Texture>(surface("Paint", "base_color")) == whole);

    run("material::set_texture", { { "material", "Paint" }, { "input", "base_color" }, { "filter", "closest" } });
    Texture changed = whole;
    changed.filter = Texture::Filter::Closest;
    BOOST_CHECK(std::get<Texture>(surface("Paint", "base_color")) == changed);

    run("material::set_texture", { { "material", "Paint" }, { "input", "geometry_normal" }, { "file", "normal.png" }, { "normal_scale", 0.5 },
        { "green", "down" } });
    const Texture normal = std::get<Texture>(surface("Paint", "geometry_normal"));
    BOOST_CHECK_EQUAL(normal.normalScale, 0.5F);
    BOOST_CHECK(normal.green == Texture::Green::Down);
}

/**
 * A texture is refused with no file, on an input that does not vary, with a choice there is not,
 * and with a setting that only a normal map takes or that one does not.
 **/
BOOST_FIXTURE_TEST_CASE(a_texture_that_does_not_suit_is_refused, Desk) {
    run("material::create", { { "name", "Paint" } });
    const std::size_t depth = document->history()->undoDepth();
    const auto set = [this](const char* input, boost::json::object given) {
        given["material"] = "Paint";
        given["input"] = input;
        return refused("material::set_texture", given);
    };
    BOOST_CHECK_EQUAL(set("base_color", { { "filter", "cubic" } }), "set_texture: a file is given, since base_color has no texture");
    BOOST_CHECK_EQUAL(set("base_color", { { "file", "" } }), "set_texture: a file is given, since base_color has no texture");
    BOOST_CHECK_EQUAL(set("geometry_thin_walled", { { "file", "a.png" } }), "set_texture: geometry_thin_walled takes no texture");
    BOOST_CHECK_EQUAL(set("base_color", { { "file", "a.png" }, { "wrap_u", "tile" } }), "set_texture: wrap_u is repeat, clamp or mirror");
    BOOST_CHECK_EQUAL(set("base_color", { { "file", "a.png" }, { "green", "up" } }),
        "set_texture: only a normal map takes a normal_scale or a green, and base_color is not a normal");
    BOOST_CHECK_EQUAL(set("geometry_normal", { { "file", "a.png" }, { "channel", "red" } }), "set_texture: a normal map takes no channel, scale or bias");
    BOOST_CHECK_EQUAL(refused("material::set_texture", { { "material", "Paint" } }), "set_texture: an input, such as base_color, is given");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * Deleting a node clears what read it. A displacement is deleted by its terminal, and the surface
 * is kept. A node is not moved or deleted without being named.
 **/
BOOST_FIXTURE_TEST_CASE(nodes_are_deleted_and_moved, Desk) {
    run("material::create", { { "name", "Stone" } });
    run("material::add_node", { { "material", "Stone" }, { "definition", "ND_fractal3d_float" }, { "name", "grain" } });
    run("material::add_node", { { "material", "Stone" }, { "definition", "ND_displacement_float" } });
    run("material::link", { { "material", "Stone" }, { "from", "grain" }, { "input", "base_weight" } });
    run("material::move_node", { { "material", "Stone" }, { "terminal", "surface" }, { "position", { 3, -1 } } });
    BOOST_CHECK(v3d::material::test::required(v3d::material::test::required(material("Stone").surface).position) == glm::vec2(3.0F, -1.0F));

    run("material::remove_node", { { "material", "Stone" }, { "node", "grain" } });
    BOOST_CHECK(material("Stone").nodes.empty());
    BOOST_CHECK(v3d::material::test::required(material("Stone").surface).inputs.empty());
    run("material::remove_node", { { "material", "Stone" }, { "terminal", "displacement" } });
    BOOST_CHECK(!material("Stone").displacement.has_value());

    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("material::remove_node", { { "material", "Stone" } }), "remove_node: a node or a terminal is given");
    BOOST_CHECK_EQUAL(refused("material::remove_node", { { "material", "Stone" }, { "terminal", "light" } }),
        "remove_node: a terminal is surface, displacement or volume");
    BOOST_CHECK_EQUAL(refused("material::remove_node", { { "material", "Stone" }, { "terminal", "surface" } }), "delete nodes: a material keeps its surface");
    BOOST_CHECK_EQUAL(refused("material::move_node", { { "material", "Stone" }, { "position", { 0, 0 } } }),
        "move_node: a node or a terminal, and a position, are given");
    BOOST_CHECK_EQUAL(refused("material::move_node", { { "material", "Stone" }, { "terminal", "surface" } }),
        "move_node: a node or a terminal, and a position, are given");
    BOOST_CHECK_EQUAL(refused("material::rename_node", { { "material", "Stone" }, { "node", "grain" }, { "name", "bumps" } }),
        "rename node: material Stone has no node grain");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * An empty material takes what faces or items wear off them. A material left out is refused, and
 * one there is not leaves the selection as it was. An input there is not cannot be cleared.
 **/
BOOST_FIXTURE_TEST_CASE(a_material_is_taken_off, Desk) {
    run("material::create", { { "name", "Paint" } });
    run("material::assign", { { "items", { "Cube" } }, { "material", "Paint" } });
    run("material::assign_faces", { { "parts", { "Cube.f[2]" } }, { "material", "" } });
    BOOST_CHECK_EQUAL(worn(2), "");
    BOOST_CHECK_EQUAL(worn(3), "Paint");
    run("material::assign", { { "items", { "Cube" } }, { "material", "" } });
    BOOST_CHECK_EQUAL(worn(3), "");

    const std::vector<std::string> selected = v3d::editor::script::selectedParts(*document->scene(), document->scene()->selection());
    BOOST_CHECK_EQUAL(refused("material::assign", { { "items", { "Cube" } } }), "assign: a material is given");
    BOOST_CHECK_EQUAL(refused("material::assign_faces", { { "parts", { "Cube.f[0]" } }, { "material", "Rust" } }),
        "assign_faces: there is no material called Rust");
    BOOST_TEST(v3d::editor::script::selectedParts(*document->scene(), document->scene()->selection()) == selected, boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(refused("material::clear", { { "material", "Paint" }, { "input", "shine" } }), "clear: the surface has no input called shine");
}

/**
 * A slot is the named item's, or the one selected mesh's, which then fills the item. A slot the
 * mesh lacks and an item there is not are refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_renamed_and_taken_out, Desk) {
    run("material::create", { { "name", "Paint" } });
    run("material::assign", { { "items", { "Cube" } }, { "material", "Paint" } });
    run("material::rename_slot", { { "slot", "Paint" }, { "name", "Shell" } });
    BOOST_CHECK_EQUAL(worn(0), "Paint");
    BOOST_TEST(cube()->geometry()->slots() == std::vector<std::string>{ "Shell" }, boost::test_tools::per_element());
    bool listed = false;
    for (const Journal::Entry& entry : table.journal()->entries()) {
        listed = listed || entry.text == R"(material.rename_slot({ item: "Cube", slot: "Paint", name: "Shell" }))";
    }
    BOOST_CHECK(listed);
    BOOST_CHECK(!refused("material::remove_slot", { { "slot", "Paint" } }).empty());
    BOOST_CHECK_EQUAL(refused("material::remove_slot", { { "item", "Sphere" }, { "slot", "Shell" } }), "remove_slot: there is no item called Sphere");
    document->scene()->deselect();
    BOOST_CHECK_EQUAL(refused("material::remove_slot", { { "slot", "Shell" } }), "remove_slot: a slot is one mesh's, so name the item or select it alone");
    run("material::remove_slot", { { "item", "Cube" }, { "slot", "Shell" } });
    BOOST_CHECK(cube()->geometry()->slots().empty());
}

/**
 * A texture set is read from the project's directory into a new material the selected mesh wears,
 * or into one of the scene's that is given to nothing. A preset, a set, a file or a material there
 * is not is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_texture_set_is_read, Desk) {
    image("robot/Robot_BaseColor.png");
    run("material::read_textures", { { "file", "robot" } });
    BOOST_CHECK_EQUAL(worn(0), "Robot");
    BOOST_CHECK_EQUAL(std::get<Texture>(surface("Robot", "base_color")).file, (project / "robot/Robot_BaseColor.png").generic_string());

    run("material::create", { { "name", "Paint" } });
    run("material::read_textures",
        { { "file", "robot/Robot_BaseColor.png" }, { "preset", "painter-metal-rough" }, { "set", "Robot" }, { "material", "Paint" }, { "items", boost::json::array() } });
    BOOST_CHECK(std::holds_alternative<Texture>(surface("Paint", "base_color")));
    BOOST_CHECK_EQUAL(worn(0), "Robot");

    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("material::read_textures", {}), "read_textures: a folder of images, or one image of a set, is given");
    BOOST_CHECK(!refused("material::read_textures", { { "file", "nowhere" } }).empty());
    BOOST_CHECK(!refused("material::read_textures", { { "file", "robot" }, { "preset", "none" } }).empty());
    BOOST_CHECK(!refused("material::read_textures", { { "file", "robot" }, { "set", "Arm" } }).empty());
    BOOST_CHECK_EQUAL(refused("material::read_textures", { { "file", "robot" }, { "material", "Rust" } }), "read_textures: there is no material called Rust");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
