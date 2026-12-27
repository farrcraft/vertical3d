/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

namespace {

/**
 * Add to some items the joints that are among others and beneath them, each before those that are
 * beneath it.
 **/
void gather(const scene::Scene& scene, const scene::Items& items, scene::Items* found) {
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        if (item->kind() == scene::item::Item::Kind::Joint) {
            found->push_back(item);
        }
        gather(scene, scene.children(item->id()), found);
    }
}

/**
 * The joints a skin follows, each once, or none when the item has no skin of the name.
 **/
scene::Items followed(const scene::Scene& scene, const command::skin::Change::Subject& subject) {
    scene::Items found;
    const scene::deform::Deformer* const skin = subject.mesh->deformers().named(subject.deformer);
    if (skin == nullptr) {
        return found;
    }
    for (const scene::deform::Skinning::Bind& bind : skin->skinning.binds) {
        const auto joint = std::ranges::find_if(scene.items(), [&bind](const auto& each) { return each->documentId() == bind.joint; });
        if (joint != scene.items().end() && std::ranges::find(found, *joint) == found.end()) {
            found.push_back(*joint);
        }
    }
    return found;
}

/**
 * The joints a command binds a skin to: those it names. With none named they are the selected
 * joints and every joint beneath them, or, with none selected, those the skin follows. They then
 * fill the parameter.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<command::skin::Change::Joints, v3d::type::Failure> jointsToFollow(const command::skin::Change::Subject& subject,
    script::Arguments* arguments, const std::string& what) {
    const scene::Scene& scene = *subject.scene;
    const std::vector<std::string> named = arguments->names("joints", [&]() {
        scene::Items chosen;
        for (const boost::shared_ptr<scene::item::Joint>& each : scene.selected<scene::item::Joint>()) {
            chosen.push_back(each);
        }
        scene::Items found;
        gather(scene, scene.uppermost(chosen), &found);
        return script::names(found.empty() ? followed(scene, subject) : found);
    });
    scene::Items items;
    if (const std::optional<std::string> problem = script::resolve(scene, named, &items)) {
        return v3d::type::fail(what + ": " + *problem);
    }
    command::skin::Change::Joints made;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(item);
        if (!joint) {
            return v3d::type::fail(what + ": " + item->name() + " is not a joint a skin can follow");
        }
        made.push_back(joint);
    }
    return made;
}

/**
 * Give a weight group the joint a command names, or none when that is empty. The group left out is
 * the geometry's only one, and the joint left out the one selected.
 * @param what what the command is called, which begins a refusal
 **/
command::skin::Change::Made mapNamed(const command::skin::Change::Subject& subject, script::Arguments* arguments, const std::string& what) {
    const std::vector<std::string>& groups = subject.mesh->geometry()->groups();
    if (!arguments->has("group") && groups.size() != 1) {
        return v3d::type::fail(what + ": " + subject.mesh->name() + (groups.empty() ? " has no weight group" : " has several weight groups. Name one"));
    }
    const std::string group = arguments->text("group", [&groups]() { return groups.front(); });
    const std::vector<boost::shared_ptr<scene::item::Joint>> selected = subject.scene->selected<scene::item::Joint>();
    if (!arguments->has("joint") && selected.size() != 1) {
        return v3d::type::fail(what + ": one joint is given or selected, or an empty name for none");
    }
    const std::string named = arguments->text("joint", [&selected]() { return selected.front()->name(); });
    const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(subject.scene->named(named));
    if (!named.empty() && !joint) {
        return v3d::type::fail(what + ": there is no joint called " + named + " a skin can follow");
    }
    return command::skin::Change::map(subject, group, joint);
}

};  // namespace

/**
 **/
SkinCommands::SkinCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void SkinCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("deform::bind", { { "item", Type::Item }, { "deformer", Type::Text }, { "joints", Type::Items } }, [this](script::Arguments* arguments) {
        return changed(arguments, "bind skin", [arguments](const Subject& subject) {
            return jointsToFollow(subject, arguments, "bind skin").and_then([&subject](const command::skin::Change::Joints& joints) {
                return command::skin::Change::bind(subject, joints);
            });
        });
    });
    table->script("deform::unbind", { { "item", Type::Item }, { "deformer", Type::Text } },
        [this](script::Arguments* arguments) { return changed(arguments, "unbind skin", command::skin::Change::unbind); });
    table->script("deform::map_group", { { "item", Type::Item }, { "deformer", Type::Text }, { "group", Type::Text }, { "joint", Type::Item } },
        [this](script::Arguments* arguments) {
            return changed(arguments, "map skin group", [arguments](const Subject& subject) { return mapNamed(subject, arguments, "map skin group"); });
        });
    table->script("deform::skin_method", { { "item", Type::Item }, { "deformer", Type::Text }, { "method", Type::Text } },
        [this](script::Arguments* arguments) {
            return changed(arguments, "set skin method", [arguments](const Subject& subject) -> Made {
                const std::string named = arguments->text("method", []() { return std::string(scene::deform::name(scene::deform::Skinning::Method::Linear)); });
                const std::optional<scene::deform::Skinning::Method> method = scene::deform::methodNamed(named);
                if (!method) {
                    std::string choices;
                    for (const scene::deform::Skinning::Method each : scene::deform::Skinning::METHODS) {
                        choices += (choices.empty() ? "" : " or ") + std::string(scene::deform::name(each));
                    }
                    return v3d::type::fail("set skin method: " + named + " is not " + choices);
                }
                return command::skin::Change::blend(subject, *method);
            });
        });
}

/**
 **/
Ran SkinCommands::changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const {
    return parts_.reporter.report(mesh(*parts_.document->scene(), arguments, what, "a skin").and_then([&](const boost::shared_ptr<scene::item::Mesh>& item) {
        Subject subject{ .scene = parts_.document->scene(), .mesh = item };
        std::vector<std::string> skins;
        for (const scene::deform::Deformer& each : item->deformers().deformers()) {
            if (each.kind->binds()) {
                skins.push_back(each.name);
            }
        }
        if (arguments->has("deformer") || skins.size() == 1) {
            subject.deformer = arguments->text("deformer", [&skins]() { return skins.front(); });
        }
        return parts_.document->deform(edit(subject));
    }));
}

};  // namespace v3d::editor::app::deform
