/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MeshCommands.h"

#include <api/brep/flat/Move.h>
#include <api/brep/Index.h>
#include <api/image/outline/Settings.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/mesh/Outlining.h>
#include <vertical3d/src/command/figure/mesh/Trace.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/figure/Weighing.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/figure/Pixels.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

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
    const Register region = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    registerEdits(region);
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
void MeshCommands::registerEdits(const Register& region) const {
    using script::Type;
    namespace mesh = command::figure::mesh;
    region("region::trace", { { "threshold", Type::Number }, { "tolerance", Type::Number }, { "padding", Type::Integer }, { "speck", Type::Integer },
        { "spacing", Type::Number } }, "trace", [this](const Subject& subject, script::Arguments* arguments) { return trace(subject, arguments); });
    region("region::add_points", { { "points", Type::Pairs } }, "add points", [this](const Subject& subject, const script::Arguments* arguments) {
        return parts_.document->figure(mesh::addPoints(subject, arguments->pairs("points")));
    });
    region("region::add_point_on_edge", { { "edge", Type::Integers }, { "share", Type::Number } }, "add point on edge",
        [this](const Subject& subject, script::Arguments* arguments) {
            return edgesOf(arguments->integers("edge"), "add point on edge").and_then([&](const std::vector<Ends>& edge) -> document::Outcome {
                if (edge.size() != 1) {
                    return v3d::type::fail("add point on edge: an edge is given, as the two points it joins");
                }
                const auto share = static_cast<float>(arguments->number("share", []() { return MIDDLE; }));
                return parts_.document->figure(mesh::addPointOnEdge(subject, edge.front(), share));
            });
        });
    region("region::move_points", { { "points", Type::Integers }, { "to", Type::Pairs }, { "image_stays", Type::Boolean } }, "move points",
        [this](const Subject& subject, script::Arguments* arguments) { return movePoints(subject, arguments); });
    region("region::remove_points", { { "points", Type::Integers } }, "remove points", [this](const Subject& subject, const script::Arguments* arguments) {
        return pointsOf(arguments->integers("points"), "remove points").and_then([&](const std::vector<v3d::brep::Index>& points) {
            return parts_.document->figure(mesh::removePoints(subject, points));
        });
    });
    region("region::fix_edges", { { "edges", Type::Integers } }, "fix edges", [this](const Subject& subject, const script::Arguments* arguments) {
        return edgesOf(arguments->integers("edges"), "fix edges").and_then([&](const std::vector<Ends>& edges) {
            return parts_.document->figure(mesh::fixEdges(subject, edges));
        });
    });
    region("region::release_edges", { { "edges", Type::Integers } }, "release edges", [this](const Subject& subject, const script::Arguments* arguments) {
        return edgesOf(arguments->integers("edges"), "release edges").and_then([&](const std::vector<Ends>& edges) {
            return parts_.document->figure(mesh::releaseEdges(subject, edges));
        });
    });
}

/**
 **/
std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure> MeshCommands::pointsOf(const std::vector<int>& numbers, const std::string& what) {
    std::vector<v3d::brep::Index> points;
    for (const int point : numbers) {
        if (point < 0) {
            return v3d::type::fail(what + ": the first point is point 0");
        }
        points.push_back(static_cast<v3d::brep::Index>(point));
    }
    return points;
}

/**
 **/
std::expected<std::vector<MeshCommands::Ends>, v3d::type::Failure> MeshCommands::edgesOf(const std::vector<int>& numbers, const std::string& what) {
    return pointsOf(numbers, what).and_then([&](const std::vector<v3d::brep::Index>& points) -> std::expected<std::vector<Ends>, v3d::type::Failure> {
        if (points.size() % 2 != 0) {
            return v3d::type::fail(what + ": an edge joins two points, and " + std::to_string(points.size()) + " numbers do not make whole edges");
        }
        std::vector<Ends> edges;
        for (std::size_t first = 0; first < points.size(); first += 2) {
            edges.push_back({ points[first], points[first + 1] });
        }
        return edges;
    });
}

/**
 **/
document::Outcome MeshCommands::trace(const Subject& subject, script::Arguments* arguments) const {
    const v3d::image::outline::Settings usual;
    const int speck = arguments->integer("speck", [&usual]() { return static_cast<int>(usual.speck); });
    if (speck < 0) {
        return v3d::type::fail("trace: a speck is of 0 pixels or more");
    }
    const command::figure::mesh::Outlining outlining{
        .outline = { .threshold = static_cast<float>(arguments->number("threshold", [&usual]() { return script::decimal(usual.threshold); })),
            .tolerance = static_cast<float>(arguments->number("tolerance", [&usual]() { return script::decimal(usual.tolerance); })),
            .padding = arguments->integer("padding", [&usual]() { return usual.padding; }), .speck = static_cast<unsigned int>(speck) },
        .spacing = arguments->has("spacing") ? std::optional(static_cast<float>(arguments->number("spacing", []() { return 0.0; }))) : std::nullopt };
    const auto pixels = [&](std::int64_t part) {
        return scene::figure::pixelsOf(*subject.scene, part,
            [this](const std::string& path) { return store::fileOf(path, parts_.document->project()->directory()).string(); });
    };
    return parts_.document->figure(command::figure::mesh::trace(subject, pixels, outlining));
}

/**
 **/
document::Outcome MeshCommands::movePoints(const Subject& subject, script::Arguments* arguments) const {
    return pointsOf(arguments->integers("points"), "move points").and_then([&](const std::vector<v3d::brep::Index>& points) -> document::Outcome {
        const std::vector<glm::vec2> to = arguments->pairs("to");
        if (points.size() != to.size()) {
            return v3d::type::fail("move points: there are " + std::to_string(points.size()) + " points and " + std::to_string(to.size()) + " places");
        }
        std::vector<v3d::brep::flat::Move> moves;
        moves.reserve(points.size());
        for (std::size_t each = 0; each < points.size(); each++) {
            moves.push_back({ .point = points[each], .to = to[each] });
        }
        return parts_.document->figure(command::figure::mesh::movePoints(subject, moves, arguments->boolean("image_stays", []() { return false; })));
    });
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
