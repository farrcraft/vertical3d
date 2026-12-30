/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "BlendCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/blend/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

namespace {

using command::blend::Change;

/**
 * A text argument, or an empty one when it was left out, which fills nothing.
 **/
std::string given(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
}

/**
 * The target a command names, or the geometry's only one, which then fills the parameter.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<std::string, v3d::type::Failure> targetGiven(const Change::Subject& subject, script::Arguments* arguments, const std::string& what) {
    const std::vector<std::string> targets = scene::deform::targetsOf(subject.mesh->geometry()->attributes());
    if (!arguments->has("target") && targets.size() != 1) {
        return v3d::type::fail(what + ": " + subject.mesh->name() +
            (targets.empty() ? " has no blend shape target" : " has several blend shape targets. Name one"));
    }
    return arguments->text("target", [&targets]() { return targets.front(); });
}

/**
 * Add a target from the mesh a command names, or from the edit since the shape was held.
 * @param what what the command is called, which begins a refusal
 **/
Change::Made added(const Change::Subject& subject, script::Arguments* arguments, const std::string& what) {
    if (!arguments->has("source")) {
        return Change::add(subject, given(arguments, "name"));
    }
    const std::string named = given(arguments, "source");
    const boost::shared_ptr<scene::item::Mesh> source = scene::item::as<scene::item::Mesh>(subject.scene->named(named));
    if (!source) {
        return v3d::type::fail(what + ": there is no mesh called " + named);
    }
    return Change::from(subject, source, given(arguments, "name"));
}

};  // namespace

/**
 **/
BlendCommands::BlendCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void BlendCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("blend::hold", { { "item", Type::Item } },
        [this](script::Arguments* arguments) { return changed(arguments, "hold shape", Change::hold); });
    table->script("blend::release", { { "item", Type::Item } },
        [this](script::Arguments* arguments) { return changed(arguments, "release shape", Change::release); });
    table->script("blend::add", { { "item", Type::Item }, { "source", Type::Item }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        const std::string what = "add blend shape target";
        return changed(arguments, what, [&](const Subject& subject) { return added(subject, arguments, what); });
    });
    table->script("blend::use", { { "item", Type::Item }, { "deformer", Type::Text }, { "target", Type::Text } }, [this](script::Arguments* arguments) {
        const std::string what = "use blend shape target";
        return changed(arguments, what, [&](const Subject& subject) {
            return targetGiven(subject, arguments, what).and_then([&](const std::string& target) {
                return Change::use({ .scene = subject.scene, .mesh = subject.mesh, .deformer = given(arguments, "deformer") }, target);
            });
        });
    });
    table->script("blend::rename", { { "item", Type::Item }, { "target", Type::Text }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        const std::string what = "rename blend shape target";
        return changed(arguments, what, [&](const Subject& subject) {
            return targetGiven(subject, arguments, what).and_then(
                [&](const std::string& target) { return Change::rename(subject, { .target = target, .name = given(arguments, "name") }); });
        });
    });
    // a script cannot call a function named delete
    table->script("blend::remove", { { "item", Type::Item }, { "target", Type::Text } }, [this](script::Arguments* arguments) {
        const std::string what = "remove blend shape target";
        return changed(arguments, what, [&](const Subject& subject) {
            return targetGiven(subject, arguments, what).and_then([&subject](const std::string& target) { return Change::remove(subject, target); });
        });
    });
}

/**
 **/
Ran BlendCommands::changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const {
    return parts_.reporter.report(mesh(*parts_.document->scene(), arguments, what, "a blend shape").and_then(
        [&](const boost::shared_ptr<scene::item::Mesh>& item) { return parts_.document->deform(edit({ .scene = parts_.document->scene(), .mesh = item })); }));
}

};  // namespace v3d::editor::app::deform
