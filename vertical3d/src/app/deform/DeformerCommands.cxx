/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DeformerCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Wrap.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

namespace {

/**
 * A text argument, or an empty one when it was left out, which fills nothing.
 **/
std::string given(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
}

};  // namespace

/**
 **/
DeformerCommands::DeformerCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void DeformerCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("deform::add", { { "item", Type::Item }, { "kind", Type::Text }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(mesh(*parts_.document->scene(), arguments, "add deformer", "a deformer").and_then(
            [this, arguments](const boost::shared_ptr<scene::item::Mesh>& item) -> document::Outcome {
                if (!arguments->has("kind")) {
                    return v3d::type::fail("add deformer: the kind of deformer is given");
                }
                return parts_.document->deform(command::Deform::add(parts_.document->scene(), item, given(arguments, "kind"), given(arguments, "name")));
            }));
    });
    add(table, "deform::add_blend_shape", { .kind = scene::deform::Blend::NAME, .title = "Blend Shape" });
    add(table, "deform::add_skin", { .kind = "skin", .title = "Skin" });
    add(table, "deform::add_wrap", { .kind = scene::deform::wrap::Wrap::NAME, .title = "Wrap" });
    // a script cannot call a function named delete
    table->script("deform::remove", { { "item", Type::Item }, { "deformer", Type::Text } }, [this](script::Arguments* arguments) {
        return changed(arguments, "remove deformer", [this](const Subject& subject) { return parts_.document->deform(command::Deform::remove(subject)); });
    });
    table->script("deform::rename", { { "item", Type::Item }, { "deformer", Type::Text }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return changed(arguments, "rename deformer",
            [this, arguments](const Subject& subject) { return parts_.document->deform(command::Deform::rename(subject, given(arguments, "name"))); });
    });
    table->script("deform::enable", { { "item", Type::Item }, { "deformer", Type::Text }, { "on", Type::Boolean } }, [this](script::Arguments* arguments) {
        return changed(arguments, "enable deformer", [this, arguments](const Subject& subject) {
            const bool on = arguments->boolean("on", [&subject]() { return !subject.mesh->deformers().named(subject.deformer)->on; });
            return parts_.document->deform(command::Deform::enable(subject, on));
        });
    });
    table->script("deform::reorder", { { "item", Type::Item }, { "deformer", Type::Text }, { "place", Type::Integer } }, [this](script::Arguments* arguments) {
        return changed(arguments, "reorder deformer", [this, arguments](const Subject& subject) -> document::Outcome {
            const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
            if (place < 0) {
                return v3d::type::fail("reorder deformer: a place is given, from 0 for the first to run");
            }
            return parts_.document->deform(command::Deform::reorder(subject, static_cast<std::size_t>(place)));
        });
    });
    table->script("deform::set", { { "item", Type::Item }, { "deformer", Type::Text }, { "setting", Type::Text }, { "value", Type::Number } },
        [this](script::Arguments* arguments) {
            return changed(arguments, "set deformer", [this, arguments](const Subject& subject) { return set(subject, arguments); });
        });
}

/**
 **/
void DeformerCommands::add(CommandTable* table, const std::string& command, const Added& added) const {
    table->script(command, { { "items", script::Type::Items } }, [this, added](script::Arguments* arguments) {
        const std::string what = "add deformer";
        return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", what).and_then([&](const scene::Items& given) -> document::Outcome {
            scene::Meshes meshes;
            for (const boost::shared_ptr<scene::item::Item>& item : given) {
                const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
                if (!mesh) {
                    return v3d::type::fail(what + ": " + item->name() + " is not a mesh");
                }
                if (std::ranges::find(meshes, mesh) == meshes.end()) {
                    meshes.push_back(mesh);
                }
            }
            return parts_.document->addDeformer(meshes, added.kind, added.title);
        }));
    });
}

/**
 **/
Ran DeformerCommands::changed(script::Arguments* arguments, const std::string& command, const Change& change) const {
    const auto found = mesh(*parts_.document->scene(), arguments, command, "a deformer");
    return parts_.reporter.report(found.and_then([&](const boost::shared_ptr<scene::item::Mesh>& item) -> document::Outcome {
        const std::vector<scene::deform::Deformer>& deformers = item->deformers().deformers();
        if (!arguments->has("deformer") && deformers.size() != 1) {
            return v3d::type::fail(command + ": " + item->name() + " has " + (deformers.empty() ? "no deformer" : "several deformers, so name one"));
        }
        const std::string named = arguments->text("deformer", [&deformers]() { return deformers.front().name; });
        if (item->deformers().named(named) == nullptr) {
            return v3d::type::fail(command + ": " + item->name() + " has no deformer called " + named);
        }
        return change({ .scene = parts_.document->scene(), .mesh = item, .deformer = named });
    }));
}

/**
 **/
document::Outcome DeformerCommands::set(const Subject& subject, script::Arguments* arguments) const {
    if (!arguments->has("setting") || !arguments->has("value")) {
        return v3d::type::fail("set deformer: a setting and a value are given");
    }
    const std::string setting = given(arguments, "setting");
    const scene::deform::Deformer& deformer = *subject.mesh->deformers().named(subject.deformer);
    if (!deformer.numbers.contains(setting)) {
        return v3d::type::fail("set deformer: " + subject.deformer + " has no setting called " + setting);
    }
    const float value = static_cast<float>(arguments->number("value", []() { return 0.0; }));
    return parts_.document->set({ subject.mesh }, scene::deform::Stack::path(deformer.id, setting), value);
}

};  // namespace v3d::editor::app::deform
