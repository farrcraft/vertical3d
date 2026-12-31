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
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/figure/Weighing.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/manipulator/FigurePart.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/tool/MeshEdit.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::app::rig {

namespace {

namespace flat = scene::item::flat;

};  // namespace

/**
 **/
MeshCommands::MeshCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void MeshCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    const auto add = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made,
        const std::optional<script::Parameter>& list) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made, list](script::Arguments* arguments) {
            const std::expected<void, v3d::type::Failure> filled =
                list ? fillChosen(arguments, *list, what) : std::expected<void, v3d::type::Failure>();
            return parts_.reporter.report(filled.and_then([&]() { return regionNamed(*parts_.document, *parts_.tools.slots, arguments, what); })
                .and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    const Register region = [add](const std::string& name, const std::vector<script::Parameter>& taken, const std::string& what, const Made& made) {
        add(name, taken, what, made, std::nullopt);
    };
    const Register chosen = [add](const std::string& name, const std::vector<script::Parameter>& taken, const std::string& what, const Made& made) {
        add(name, taken, what, made, taken.front());
    };
    registerTool(table);
    registerEdits({ .region = region, .chosen = chosen });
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
void MeshCommands::registerTool(CommandTable* table) const {
    const auto turn = [this, table](const std::string& name, tool::MeshEdit::Mode mode) {
        table->script(name, [this, mode]() -> Ran {
            parts_.tools.editMesh(mode);
            return {};
        });
        table->check(name, [this, mode]() { return parts_.tools.mesh->mode() == mode; });
    };
    turn("mesh::draw", tool::MeshEdit::Mode::Draw);
    turn("mesh::erase", tool::MeshEdit::Mode::Erase);
    table->press("mesh::image_stays", [this]() { parts_.tools.meshSettings->imageStays = !parts_.tools.meshSettings->imageStays; });
    table->check("mesh::image_stays", [this]() { return parts_.tools.meshSettings->imageStays; });
}

/**
 **/
void MeshCommands::registerEdits(const Registers& registers) const {
    using script::Type;
    namespace mesh = command::figure::mesh;
    const auto& [region, chosen] = registers;
    region("region::trace", { { "threshold", Type::Number }, { "tolerance", Type::Number }, { "padding", Type::Integer }, { "speck", Type::Integer },
        { "spacing", Type::Number } }, "trace", [this](const Subject& subject, script::Arguments* arguments) { return trace(subject, arguments); });
    region("region::add_points", { { "points", Type::Pairs } }, "add points", [this](const Subject& subject, const script::Arguments* arguments) {
        return parts_.document->figure(mesh::addPoints(subject, arguments->pairs("points")));
    });
    region("region::draw_edge", { { "from", Type::Integer }, { "to", Type::Pair }, { "edge", Type::Integers }, { "share", Type::Number } }, "draw edge",
        [this](const Subject& subject, script::Arguments* arguments) { return drawEdge(subject, arguments); });
    chosen("region::add_point_on_edge", { { "edge", Type::Integers }, { "share", Type::Number } }, "add point on edge",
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
    chosen("region::remove_points", { { "points", Type::Integers } }, "remove points", [this](const Subject& subject, const script::Arguments* arguments) {
        return pointsOf(arguments->integers("points"), "remove points").and_then([&](const std::vector<v3d::brep::Index>& points) {
            return parts_.document->figure(mesh::removePoints(subject, points));
        });
    });
    chosen("region::fix_edges", { { "edges", Type::Integers } }, "fix edges", [this](const Subject& subject, const script::Arguments* arguments) {
        return edgesOf(arguments->integers("edges"), "fix edges").and_then([&](const std::vector<Ends>& edges) {
            return parts_.document->figure(mesh::fixEdges(subject, edges));
        });
    });
    chosen("region::release_edges", { { "edges", Type::Integers } }, "release edges", [this](const Subject& subject, const script::Arguments* arguments) {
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
void MeshCommands::gather(std::vector<Chosen>* found, const Chosen& part) {
    if (!std::holds_alternative<flat::Mesh>(part.figure->setup().attachments[part.attachment].shape)) {
        return;
    }
    if (found->empty() || found->back().figure != part.figure || found->back().attachment != part.attachment) {
        found->push_back({ .figure = part.figure, .attachment = part.attachment });
    }
    std::vector<int>& numbers = found->back().numbers;
    numbers.insert(numbers.end(), part.numbers.begin(), part.numbers.end());
}

/**
 **/
std::vector<MeshCommands::Chosen> MeshCommands::chosenPoints() const {
    const scene::Scene& scene = *parts_.document->scene();
    std::vector<Chosen> found;
    for (const manipulator::FigurePart& part : manipulator::FigurePart::selected(scene, scene::item::Component::Vertex, scene.evaluate())) {
        for (const v3d::brep::Index point : part.points) {
            if (const std::optional<flat::outline::Spot> at = flat::outline::pointAt(part.figure->setup(), point)) {
                gather(&found, { .figure = part.figure, .attachment = at->attachment, .numbers = { static_cast<int>(at->point) } });
            }
        }
    }
    return found;
}

/**
 **/
std::vector<MeshCommands::Chosen> MeshCommands::chosenEdges() const {
    const scene::Scene& scene = *parts_.document->scene();
    std::vector<Chosen> found;
    for (const manipulator::FigurePart& part : manipulator::FigurePart::selected(scene, scene::item::Component::Edge, scene.evaluate())) {
        for (const flat::outline::Edge& edge : flat::outline::edgesAt(part.figure->setup(), part.edges)) {
            if (part.controls.contains(edge.attachment)) {
                gather(&found, { .figure = part.figure, .attachment = edge.attachment,
                    .numbers = { static_cast<int>(edge.ends[0]), static_cast<int>(edge.ends[1]) } });
            }
        }
    }
    if (!found.empty()) {
        return found;
    }
    found = chosenPoints();
    if (found.size() == 1 && found.front().numbers.size() != 2) {
        found.clear();
    }
    return found;
}

/**
 **/
std::expected<void, v3d::type::Failure> MeshCommands::fillChosen(script::Arguments* arguments, const script::Parameter& list, const std::string& what) const {
    if (arguments->has(list.name)) {
        return {};
    }
    const std::vector<Chosen> found = list.name == "points" ? chosenPoints() : chosenEdges();
    if (found.empty()) {
        return {};
    }
    if (found.size() > 1) {
        return v3d::type::fail(what + ": parts of several meshes are selected, so select those of one");
    }
    const Chosen& chosen = found.front();
    const Subject subject = command::figure::mesh::subjectOf(parts_.document->scene(), chosen.figure, chosen.figure->setup().attachments[chosen.attachment]);
    const std::vector<std::pair<std::string, std::string>> names{ { "figure", chosen.figure->name() }, { "slot", subject.slot }, { "region", subject.region },
        { "skin", subject.skin } };
    const auto other = [arguments](const std::pair<std::string, std::string>& each) {
        return arguments->has(each.first) && textOf(arguments, each.first) != each.second;
    };
    if (std::ranges::any_of(names, other)) {
        return {};
    }
    for (const std::pair<std::string, std::string>& each : names) {
        if (!each.second.empty()) {
            std::ignore = arguments->text(each.first, [&each]() { return each.second; });
        }
    }
    std::ignore = arguments->integers(list.name, [&chosen]() { return chosen.numbers; });
    return {};
}

/**
 **/
document::Outcome MeshCommands::trace(const Subject& subject, script::Arguments* arguments) const {
    const command::figure::mesh::Outlining& held = parts_.tools.meshSettings->tracing;
    const v3d::image::outline::Settings& usual = held.outline;
    const int speck = arguments->integer("speck", [&usual]() { return static_cast<int>(usual.speck); });
    if (speck < 0) {
        return v3d::type::fail("trace: a speck is of 0 pixels or more");
    }
    const command::figure::mesh::Outlining outlining{
        .outline = { .threshold = static_cast<float>(arguments->number("threshold", [&usual]() { return script::decimal(usual.threshold); })),
            .tolerance = static_cast<float>(arguments->number("tolerance", [&usual]() { return script::decimal(usual.tolerance); })),
            .padding = arguments->integer("padding", [&usual]() { return usual.padding; }), .speck = static_cast<unsigned int>(speck) },
        .spacing = held.spacing || arguments->has("spacing")
            ? std::optional(static_cast<float>(arguments->number("spacing", [&held]() { return script::decimal(*held.spacing); }))) : std::nullopt };
    return parts_.document->traceMesh(subject, outlining);
}

/**
 **/
document::Outcome MeshCommands::drawEdge(const Subject& subject, script::Arguments* arguments) const {
    const std::string what = "draw edge";
    const std::optional<glm::vec2> to = pairOf(*arguments, "to");
    const bool edge = arguments->has("edge");
    if (!arguments->has("from") || to.has_value() == edge) {
        return v3d::type::fail(what + ": the point it starts from is given, with a place inside the mesh or an edge to end on");
    }
    return pointsOf({ arguments->integer("from", []() { return 0; }) }, what).and_then([&](const std::vector<v3d::brep::Index>& from) {
        return edgesOf(arguments->integers("edge"), what).and_then([&](const std::vector<Ends>& edges) -> document::Outcome {
            if (edge && edges.size() != 1) {
                return v3d::type::fail(what + ": an edge is given as the two points it joins");
            }
            command::figure::mesh::EdgeEnd end{ .inside = to.value_or(glm::vec2(0.0F)) };
            if (edge) {
                end.edge = edges.front();
                end.share = static_cast<float>(arguments->number("share", []() { return MIDDLE; }));
            }
            return parts_.document->figure(command::figure::mesh::drawEdge(subject, from.front(), end));
        });
    });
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
