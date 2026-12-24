/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MaterialCommands.h"

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/MaterialInputs.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/store/Project.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::app {

namespace {

using Address = MaterialInputs::Address;

/**
 * What puts a command's name before why it refused.
 **/
std::function<v3d::type::Failure(const v3d::type::Failure&)> saidBy(const std::string& command) {
    return [command](const v3d::type::Failure& failure) {
        v3d::type::Failure named = failure;
        named.reason = command + ": " + failure.reason;
        return named;
    };
}

};  // namespace

/**
 **/
MaterialCommands::MaterialCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void MaterialCommands::registerCommands(CommandTable* table) const {
    table->script("material::create", { { "name", script::Type::Text } }, [this](script::Arguments* arguments) {
        // a name left out is the one a new material is given
        return parts_.reporter.report(parts_.document->createMaterial(inputs(arguments).text("name")));
    });
    table->script("material::duplicate", { { "material", script::Type::Text } }, [this](script::Arguments* arguments) {
        return edited(arguments, "duplicate", [this](const v3d::material::Material& material, script::Arguments* /*arguments*/) {
            return parts_.document->duplicateMaterial(material.id);
        });
    });
    table->script("material::rename", { { "material", script::Type::Text }, { "name", script::Type::Text } }, [this](script::Arguments* arguments) {
        return edited(arguments, "rename", [this](const v3d::material::Material& material, script::Arguments* given) {
            return parts_.document->renameMaterial(material.id, inputs(given).text("name"));
        });
    });
    // a script cannot call a function named delete
    table->script("material::remove", { { "material", script::Type::Text } }, [this](script::Arguments* arguments) {
        return edited(arguments, "remove", [this](const v3d::material::Material& material, script::Arguments* /*arguments*/) {
            return parts_.document->deleteMaterial(material.id);
        });
    });
    registerInputs(table);
    registerNodes(table);
    registerAssignment(table);
    registerSlots(table);
}

/**
 **/
void MaterialCommands::registerInputs(CommandTable* table) const {
    table->script("material::set", { { "material", script::Type::Text }, { "input", script::Type::Text }, { "value", script::Type::Number },
        { "color", script::Type::Numbers }, { "vector", script::Type::Numbers }, { "text", script::Type::Text }, { "file", script::Type::Text },
        { "on", script::Type::Boolean }, { "attribute", script::Type::Text }, { "space", script::Type::Text }, { "node", script::Type::Text },
        { "terminal", script::Type::Text } }, [this](script::Arguments* arguments) {
            return edited(arguments, "set", [this](const v3d::material::Material& material, script::Arguments* given) { return set(material, given); });
        });
    table->script("material::set_texture", { { "material", script::Type::Text }, { "input", script::Type::Text }, { "file", script::Type::Text },
        { "space", script::Type::Text }, { "uvs", script::Type::Text }, { "wrap_u", script::Type::Text }, { "wrap_v", script::Type::Text },
        { "filter", script::Type::Text }, { "offset", script::Type::Pair }, { "rotation", script::Type::Number }, { "uv_scale", script::Type::Pair },
        { "channel", script::Type::Text }, { "scale", script::Type::Numbers }, { "bias", script::Type::Numbers },
        { "normal_scale", script::Type::Number }, { "green", script::Type::Text }, { "node", script::Type::Text },
        { "terminal", script::Type::Text } }, [this](script::Arguments* arguments) {
            return edited(arguments, "set_texture",
                [this](const v3d::material::Material& material, script::Arguments* given) { return setTexture(material, given); });
        });
    table->script("material::clear", { { "material", script::Type::Text }, { "input", script::Type::Text }, { "node", script::Type::Text },
        { "terminal", script::Type::Text } }, [this](script::Arguments* arguments) {
            return edited(arguments, "clear", [this](const v3d::material::Material& material, script::Arguments* given) { return clear(material, given); });
        });
    table->script("material::link", { { "material", script::Type::Text }, { "from", script::Type::Text }, { "output", script::Type::Text },
        { "input", script::Type::Text }, { "node", script::Type::Text }, { "terminal", script::Type::Text } }, [this](script::Arguments* arguments) {
            return edited(arguments, "link", [this](const v3d::material::Material& material, script::Arguments* given) { return link(material, given); });
        });
}

/**
 **/
void MaterialCommands::registerNodes(CommandTable* table) const {
    table->script("material::add_node", { { "material", script::Type::Text }, { "definition", script::Type::Text }, { "name", script::Type::Text } },
        [this](script::Arguments* arguments) {
            return edited(arguments, "add_node", [this](const v3d::material::Material& material, script::Arguments* given) -> document::Outcome {
                if (!given->has("definition")) {
                    return v3d::type::fail("add_node: a MaterialX definition, such as ND_noise3d_color3, is given");
                }
                const MaterialInputs said = inputs(given);
                return parts_.document->addPatternNode(material.id, { .definition = said.text("definition"), .name = said.text("name") });
            });
        });
    table->script("material::remove_node", { { "material", script::Type::Text }, { "node", script::Type::Text }, { "terminal", script::Type::Text } },
        [this](script::Arguments* arguments) {
            return edited(arguments, "remove_node", [this](const v3d::material::Material& material, script::Arguments* given) -> document::Outcome {
                if (!given->has("node") && !given->has("terminal")) {
                    return v3d::type::fail("remove_node: a node or a terminal is given");
                }
                return inputs(given).address().transform_error(saidBy("remove_node")).and_then(
                    [this, &material](const Address& address) { return parts_.document->removePatternNodes(material.id, { address }); });
            });
        });
    table->script("material::rename_node", { { "material", script::Type::Text }, { "node", script::Type::Text }, { "name", script::Type::Text } },
        [this](script::Arguments* arguments) {
            return edited(arguments, "rename_node", [this](const v3d::material::Material& material, script::Arguments* given) {
                const MaterialInputs said = inputs(given);
                return parts_.document->renamePatternNode(material.id, said.text("node"), said.text("name"));
            });
        });
    table->script("material::move_node", { { "material", script::Type::Text }, { "node", script::Type::Text }, { "terminal", script::Type::Text },
        { "position", script::Type::Pair } }, [this](script::Arguments* arguments) {
            return edited(arguments, "move_node", [this](const v3d::material::Material& material, script::Arguments* given) -> document::Outcome {
                const std::vector<float> position = given->numbers("position");
                if (position.size() != 2 || (!given->has("node") && !given->has("terminal"))) {
                    return v3d::type::fail("move_node: a node or a terminal, and a position, are given");
                }
                return inputs(given).address().transform_error(saidBy("move_node")).and_then([this, &material, &position](const Address& address) {
                    return parts_.document->movePatternNodes(material.id, { { .node = address, .position = glm::vec2(position[0], position[1]) } });
                });
            });
        });
}

/**
 **/
void MaterialCommands::registerAssignment(CommandTable* table) const {
    table->script("material::assign", { { "items", script::Type::Items }, { "material", script::Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(worn(arguments, "assign").and_then([this, arguments](const v3d::material::Id& id) {
            return items(*parts_.document->scene(), arguments, "items", "assign").and_then(
                [this, &id](const scene::Items& items) { return parts_.document->assignMaterial(items, id); });
        }));
    });
    table->script("material::assign_faces", { { "parts", script::Type::Parts }, { "material", script::Type::Text } },
        [this](script::Arguments* arguments) -> Ran {
            // the material is found first, so a refusal leaves the selection as it was
            const std::expected<v3d::material::Id, v3d::type::Failure> id = worn(arguments, "assign_faces");
            if (!id) {
                return parts_.reporter.refuse(id.error().reason);
            }
            return masked(parts_.reporter, parts_.tools, parts_.document->scene().get(), arguments, selection::SelectMask::Face, "assign faces",
                [this, &id]() { return parts_.document->assignMaterialToFaces(*id); });
        });
    table->script("material::read_textures", { { "file", script::Type::Text }, { "preset", script::Type::Text }, { "set", script::Type::Text },
        { "material", script::Type::Text }, { "items", script::Type::Items } }, [this](script::Arguments* arguments) { return readTextures(arguments); });
}

/**
 **/
void MaterialCommands::registerSlots(CommandTable* table) const {
    using Wearer = boost::shared_ptr<scene::item::Mesh>;
    table->script("material::rename_slot", { { "item", script::Type::Item }, { "slot", script::Type::Text }, { "name", script::Type::Text } },
        [this](script::Arguments* arguments) {
            return parts_.reporter.report(wearer(arguments, "rename_slot").and_then([this, arguments](const Wearer& item) {
                const MaterialInputs said = inputs(arguments);
                return parts_.document->renameSlot(item, { .slot = said.text("slot"), .name = said.text("name") });
            }));
        });
    table->script("material::remove_slot", { { "item", script::Type::Item }, { "slot", script::Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(wearer(arguments, "remove_slot").and_then(
            [this, arguments](const Wearer& item) { return parts_.document->removeSlot(item, inputs(arguments).text("slot")); }));
    });
}

/**
 **/
Ran MaterialCommands::edited(script::Arguments* arguments, const std::string& command, const Edit& edit) const {
    return parts_.reporter.report(material(arguments, command).and_then([arguments, &edit](const Held& held) { return edit(*held, arguments); }));
}

/**
 **/
std::expected<MaterialCommands::Held, v3d::type::Failure> MaterialCommands::material(script::Arguments* arguments, const std::string& command) const {
    if (!arguments->has("material")) {
        return v3d::type::fail(command + ": a material is given");
    }
    const std::string name = inputs(arguments).text("material");
    Held found = parts_.document->scene()->materialNamed(name);
    if (!found) {
        return v3d::type::fail(command + ": there is no material called " + name);
    }
    return found;
}

/**
 **/
std::expected<v3d::material::Id, v3d::type::Failure> MaterialCommands::worn(script::Arguments* arguments, const std::string& command) const {
    if (arguments->has("material") && inputs(arguments).text("material").empty()) {
        return v3d::material::Id();
    }
    return material(arguments, command).transform([](const Held& held) { return held->id; });
}

/**
 **/
std::expected<boost::shared_ptr<scene::item::Mesh>, v3d::type::Failure> MaterialCommands::wearer(script::Arguments* arguments,
    const std::string& command) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
    if (!arguments->has("item") && selected.size() != 1) {
        return v3d::type::fail(command + ": a slot is one mesh's, so name the item or select it alone");
    }
    const std::string named = arguments->text("item", [&selected]() { return selected.front()->name(); });
    const boost::shared_ptr<scene::item::Item> item = scene.named(named);
    if (!item) {
        return v3d::type::fail(command + ": there is no item called " + named);
    }
    boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
    if (!mesh) {
        return v3d::type::fail(command + ": " + named + " is not a mesh");
    }
    return mesh;
}

/**
 **/
MaterialInputs MaterialCommands::inputs(script::Arguments* arguments) const {
    return MaterialInputs(arguments, parts_.document->project()->directory());
}

/**
 **/
document::Outcome MaterialCommands::set(const v3d::material::Material& material, script::Arguments* arguments) const {
    if (!arguments->has("input")) {
        return v3d::type::fail("set: an input, such as base_color, is given");
    }
    const MaterialInputs said = inputs(arguments);
    return said.address().transform_error(saidBy("set")).and_then([&](const Address& address) {
        return said.value(material, address).transform_error(saidBy("set")).and_then(
            [&](const v3d::material::Input& input) { return parts_.document->setMaterialInput(material.id, address, input); });
    });
}

/**
 **/
document::Outcome MaterialCommands::setTexture(const v3d::material::Material& material, script::Arguments* arguments) const {
    if (!arguments->has("input")) {
        return v3d::type::fail("set_texture: an input, such as base_color, is given");
    }
    const MaterialInputs said = inputs(arguments);
    return said.address().transform_error(saidBy("set_texture")).and_then([&](const Address& address) {
        return said.texture(material, address).transform_error(saidBy("set_texture")).and_then(
            [&](const v3d::material::Input& input) { return parts_.document->setMaterialInput(material.id, address, input); });
    });
}

/**
 **/
document::Outcome MaterialCommands::clear(const v3d::material::Material& material, script::Arguments* arguments) const {
    if (!arguments->has("input")) {
        return v3d::type::fail("clear: an input, such as base_color, is given");
    }
    return inputs(arguments).address().transform_error(saidBy("clear")).and_then([&](const Address& address) {
        return MaterialInputs::has(material, address).transform_error(saidBy("clear")).and_then(
            [&]() { return parts_.document->setMaterialInput(material.id, address, {}); });
    });
}

/**
 **/
document::Outcome MaterialCommands::link(const v3d::material::Material& material, script::Arguments* arguments) const {
    if (!arguments->has("from") || !arguments->has("input")) {
        return v3d::type::fail("link: the node to read from, and an input, are given");
    }
    const MaterialInputs said = inputs(arguments);
    return said.address().transform_error(saidBy("link")).and_then([&](const Address& address) {
        return parts_.document->linkPatterns(material.id, { .fed = address, .from = { .node = said.text("from"), .output = said.text("output") } });
    });
}

/**
 **/
Ran MaterialCommands::readTextures(script::Arguments* arguments) const {
    const MaterialInputs said = inputs(arguments);
    const std::string file = said.file("file");
    if (file.empty()) {
        return parts_.reporter.refuse("read_textures: a folder of images, or one image of a set, is given");
    }
    document::Document::Textures textures{ .preset = said.text("preset"), .set = said.text("set") };
    if (arguments->has("material")) {
        const std::expected<Held, v3d::type::Failure> into = material(arguments, "read_textures");
        if (!into) {
            return parts_.reporter.refuse(into.error().reason);
        }
        textures.into.material = (*into)->id;
    }
    // the set is given to the selected meshes, as File > Import > Texture Set gives it
    const scene::Scene& scene = *parts_.document->scene();
    arguments->names("items", [&scene]() {
        std::vector<std::string> names;
        for (const boost::shared_ptr<scene::item::Mesh>& mesh : scene.selected<scene::item::Mesh>()) {
            names.push_back(mesh->name());
        }
        return names;
    });
    return parts_.reporter.report(items(scene, arguments, "items", "read_textures").and_then([&](const scene::Items& wearers) {
        textures.into.wearers = wearers;
        return parts_.document->readTextures(file, textures);
    }));
}

};  // namespace v3d::editor::app
