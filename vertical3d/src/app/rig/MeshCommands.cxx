/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MeshCommands.h"

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/figure/Weighing.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

/**
 **/
MeshCommands::MeshCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void MeshCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    using Made = std::function<document::Outcome(const Subject& subject, script::Arguments* arguments)>;
    const auto region = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    region("region::mesh", { { "points", Type::Pairs }, { "uvs", Type::Pairs }, { "triangles", Type::Integers } }, "make mesh",
        [this](const Subject& subject, const script::Arguments* arguments) { return make(subject, *arguments); });
    region("region::link", { { "to", Type::Text }, { "to_skin", Type::Text }, { "name", Type::Text }, { "files", Type::Texts } }, "link mesh",
        [this](const Subject& subject, script::Arguments* arguments) { return link(subject, arguments); });
    region("region::source", { { "source_slot", Type::Text }, { "source", Type::Text }, { "source_skin", Type::Text } }, "mesh source",
        [this](const Subject& subject, script::Arguments* arguments) { return source(subject, arguments); });
    region("region::bind", { { "joints", Type::Items } }, "bind region",
        [this](const Subject& subject, script::Arguments* arguments) { return bind(subject, arguments); });
    region("region::unbind", {}, "unbind region", [this](const Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->figure(command::figure::unbindRegion(subject));
    });
    region("region::weigh", { { "points", Type::Integers }, { "joint", Type::Item }, { "weight", Type::Number }, { "normalize", Type::Boolean } }, "region weights",
        [this](const Subject& subject, script::Arguments* arguments) { return weigh(subject, arguments); });
}

/**
 **/
document::Outcome MeshCommands::make(const Subject& subject, const script::Arguments& arguments) const {
    command::figure::Tracing tracing{ .points = arguments.pairs("points"), .uvs = arguments.pairs("uvs") };
    for (const int point : arguments.integers("triangles")) {
        if (point < 0) {
            return v3d::type::fail("make mesh: the first point of a mesh is point 0");
        }
        tracing.triangles.push_back(static_cast<std::uint32_t>(point));
    }
    return parts_.document->figure(command::figure::makeMesh(subject, tracing));
}

/**
 **/
document::Outcome MeshCommands::link(const Subject& subject, script::Arguments* arguments) const {
    const std::string to = arguments->text("to", [&subject]() { return subject.slot; });
    return parts_.document->linkMesh(subject, { .slot = to, .name = textOf(arguments, "name"), .skin = textOf(arguments, "to_skin") },
        textsOf(arguments, "files"));
}

/**
 **/
document::Outcome MeshCommands::source(const Subject& subject, script::Arguments* arguments) const {
    const std::string named = textOf(arguments, "source");
    if (named.empty()) {
        return v3d::type::fail("mesh source: a source is given, by the name of a mesh");
    }
    const std::string slot = arguments->text("source_slot", [&subject]() { return subject.slot; });
    return parts_.document->figure(command::figure::changeSource(subject, { .slot = slot, .region = named, .skin = textOf(arguments, "source_skin") }));
}

/**
 **/
document::Outcome MeshCommands::bind(const Subject& subject, script::Arguments* arguments) const {
    std::vector<boost::shared_ptr<scene::item::flat::Joint>> joints;
    for (const std::string& name : textsOf(arguments, "joints")) {
        const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(subject.scene->named(name));
        if (!joint) {
            return v3d::type::fail("bind region: there is no 2D joint called " + name);
        }
        joints.push_back(joint);
    }
    return parts_.document->figure(command::figure::bindRegion(subject, joints));
}

/**
 **/
document::Outcome MeshCommands::weigh(const Subject& subject, script::Arguments* arguments) const {
    if (!arguments->has("points") || !arguments->has("weight")) {
        return v3d::type::fail("region weights: points and a weight are given");
    }
    return jointNamed(*parts_.document, arguments, "region weights").and_then([&](const boost::shared_ptr<scene::item::flat::Joint>& joint) -> document::Outcome {
        command::figure::Weighing weighing{ .points = {}, .joint = joint, .weight = static_cast<float>(arguments->number("weight", []() { return 1.0; })),
            .whole = arguments->boolean("normalize", []() { return true; }) };
        for (const int point : arguments->integers("points")) {
            if (point < 0) {
                return v3d::type::fail("region weights: the first point is point 0");
            }
            weighing.points.push_back(static_cast<v3d::brep::Index>(point));
        }
        return parts_.document->figure(command::figure::weighRegion(subject, weighing));
    });
}

};  // namespace v3d::editor::app::rig
