/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "BrushCommands.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app::rig {

namespace {

using script::Type;
using v3d::brep::weight::brush::Brush;
using v3d::brep::weight::brush::Eye;

/**
 * The names a script gives the brushes and their falloffs, in the order they are declared.
 **/
constexpr std::array<const char*, 4> KINDS{ "add", "remove", "replace", "smooth" };
constexpr std::array<const char*, 3> FALLOFFS{ "smooth", "linear", "constant" };

/**
 * The value a name stands for, or nothing when it is none of them.
 **/
template <typename Value, std::size_t Count>
std::optional<Value> named(const std::array<const char*, Count>& names, const std::string& name) {
    const auto found = std::ranges::find(names, name);
    // the names are in the order of the values, so a place among them is one
    return found == names.end() ? std::nullopt : std::optional(static_cast<Value>(found - names.begin()));
}

template <typename Value, std::size_t Count>
std::string nameOf(const std::array<const char*, Count>& names, Value value) {
    return names.at(static_cast<std::size_t>(value));
}

/**
 * Whether an item is a mesh that has a weight group, or a figure with such a mesh.
 **/
bool holds(const boost::shared_ptr<scene::item::Item>& item, const std::string& group) {
    if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
        return v3d::brep::weight::groupNamed(*mesh->geometry(), group).has_value();
    }
    const boost::shared_ptr<scene::item::flat::Figure> figure = scene::item::as<scene::item::flat::Figure>(item);
    return figure && std::ranges::any_of(figure->setup().attachments, [&group](const scene::item::flat::Attachment& attachment) {
        const auto* const mesh = std::get_if<scene::item::flat::Mesh>(&attachment.shape);
        return mesh != nullptr && v3d::brep::weight::groupNamed(*mesh->geometry, group).has_value();
    });
}

};  // namespace

/**
 **/
BrushCommands::BrushCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void BrushCommands::registerCommands(CommandTable* table) const {
    table->script("weight::paint", { { "item", Type::Item }, { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text },
        { "group", Type::Text }, { "stroke", Type::Vectors }, { "brush", Type::Text }, { "radius", Type::Number }, { "strength", Type::Number },
        { "falloff", Type::Text }, { "weight", Type::Number }, { "eye", Type::Vector }, { "toward", Type::Vector }, { "through", Type::Boolean },
        { "mirror", Type::Text }, { "offset", Type::Number }, { "locked", Type::Texts }, { "limit", Type::Integer }, { "normalize", Type::Boolean },
        { "skin", Type::Text } },
        [this](script::Arguments* arguments) { return paint(arguments); });
    table->script("brush::set", { { "brush", Type::Text }, { "radius", Type::Number }, { "strength", Type::Number }, { "falloff", Type::Text },
        { "weight", Type::Number }, { "through", Type::Boolean }, { "mirror", Type::Text }, { "offset", Type::Number }, { "locked", Type::Texts },
        { "limit", Type::Integer }, { "normalize", Type::Boolean } }, [this](script::Arguments* arguments) { return set(arguments); });
    table->script("brush::on", [this]() -> Ran {
        parts_.tools.paint();
        return {};
    });
    table->check("brush::on", [this]() { return parts_.tools.brush->on(); });
    for (const char* name : KINDS) {
        const Brush::Kind kind = *named<Brush::Kind>(KINDS, name);
        table->script(std::string("brush::") + name, [this, kind]() -> Ran {
            command::weight::Painting made = parts_.tools.brush->painting();
            made.brush.kind = kind;
            parts_.tools.brush->painting(made);
            parts_.tools.paint();
            return {};
        });
        table->check(std::string("brush::") + name, [this, kind]() {
            return parts_.tools.brush->on() && parts_.tools.brush->painting().brush.kind == kind;
        });
    }
    table->press("brush::larger", [this]() { parts_.tools.brush->grow(1); });
    table->press("brush::smaller", [this]() { parts_.tools.brush->grow(-1); });
    table->press("brush::stronger", [this]() { parts_.tools.brush->strengthen(1); });
    table->press("brush::weaker", [this]() { parts_.tools.brush->strengthen(-1); });
    table->script("view::weights", { { "group", Type::Text }, { "limit", Type::Integer } }, [this](script::Arguments* arguments) { return show(arguments); });
}

/**
 **/
Ran BrushCommands::paint(script::Arguments* arguments) const {
    const auto refuse = [this](const v3d::type::Failure& failure) { return parts_.reporter.refuse("paint weights: " + failure.reason); };
    const std::expected<command::weight::Target, v3d::type::Failure> subject = this->subject(arguments);
    if (!subject) {
        return parts_.reporter.refuse(subject.error().reason);
    }
    const std::expected<command::weight::Target, v3d::type::Failure> painted = subject->painted();
    if (!painted) {
        return refuse(painted.error());
    }
    if (!arguments->has("stroke")) {
        return parts_.reporter.refuse("paint weights: the places of the stroke are given");
    }
    if (!arguments->has("radius")) {
        return parts_.reporter.refuse("paint weights: the radius of the brush is given");
    }
    if (arguments->has("limit") && arguments->integer("limit", {}) < 1) {
        return parts_.reporter.refuse("paint weights: the limit is at least 1");
    }
    const std::expected<std::string, v3d::type::Failure> group = this->group(*painted, arguments);
    if (!group) {
        return refuse(group.error());
    }
    std::expected<command::weight::Painting, v3d::type::Failure> painting = BrushCommands::painting({}, arguments);
    if (!painting) {
        return refuse(painting.error());
    }
    painting->group = *group;
    const std::expected<std::optional<Eye>, v3d::type::Failure> eye = BrushCommands::eye(arguments);
    if (!eye) {
        return refuse(eye.error());
    }
    const auto shares = command::weight::stroked(*subject, painting->brush, arguments->vectors("stroke"), *eye);
    if (!shares) {
        return refuse(shares.error());
    }
    return parts_.reporter.report(parts_.document->weigh(command::weight::paint(*painted, *painting, *shares)));
}

/**
 **/
std::expected<command::weight::Target, v3d::type::Failure> BrushCommands::subject(script::Arguments* arguments) const {
    const std::string what = "paint weights";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    const std::expected<bool, v3d::type::Failure> figure = actsOnFigure(*parts_.document, *parts_.tools.slots, *arguments, what);
    if (!figure) {
        return std::unexpected(figure.error());
    }
    if (!*figure) {
        return mesh(*scene, arguments, what, "a weight").transform([&scene](const boost::shared_ptr<scene::item::Mesh>& item) {
            return command::weight::Target{ .scene = scene, .mesh = item };
        });
    }
    const bool named = arguments->has("figure") || arguments->has("slot") || arguments->has("region") || arguments->has("skin");
    const auto brushed = named ? std::nullopt : std::optional(parts_.tools.brush->subject());
    if (brushed && *brushed && (*brushed)->posed != nullptr) {
        const command::figure::Change::Subject part = command::figure::mesh::subjectOf(scene, (*brushed)->posed->figure, (*brushed)->attachment());
        std::ignore = arguments->text("figure", [&part]() { return part.figure->name(); });
        std::ignore = arguments->text("slot", [&part]() { return part.slot; });
        std::ignore = arguments->text("region", [&part]() { return part.region; });
        if (!part.skin.empty()) {
            std::ignore = arguments->text("skin", [&part]() { return part.skin; });
        }
    }
    return regionNamed(*parts_.document, *parts_.tools.slots, arguments, what).transform([](const command::figure::Change::Subject& part) {
        return command::weight::Target{ .scene = part.scene, .part = part };
    });
}

/**
 **/
std::expected<std::string, v3d::type::Failure> BrushCommands::group(const command::weight::Target& mesh, script::Arguments* arguments) const {
    const boost::shared_ptr<const v3d::brep::BRep> held = mesh.geometry().value();
    const v3d::brep::BRep& geometry = *held;
    const view::weight::Shown& weights = *parts_.tools.weights;
    const std::optional<v3d::brep::Index> shown = mesh.part ? weights.ofFigure(geometry) : weights.of(geometry);
    if (!arguments->has("group") && !shown) {
        const bool lacks = mesh.part && !weights.group.empty();
        const std::string several = lacks ? " has no weight group called " + weights.group : " has several weight groups";
        return v3d::type::fail(mesh.name() + (geometry.groups().empty() ? " has no weight group" : several + ". Name one"));
    }
    return arguments->text("group", [&]() { return geometry.groups()[*shown]; });
}

/**
 **/
std::expected<command::weight::Painting, v3d::type::Failure> BrushCommands::painting(const command::weight::Painting& held, script::Arguments* arguments) {
    command::weight::Painting made = held;
    const std::string brush = arguments->text("brush", [&held]() { return nameOf(KINDS, held.brush.kind); });
    const std::optional<Brush::Kind> kind = named<Brush::Kind>(KINDS, brush);
    if (!kind) {
        return v3d::type::fail(brush + " is not a brush, which is add, remove, replace or smooth");
    }
    const std::string shape = arguments->text("falloff", [&held]() { return nameOf(FALLOFFS, held.brush.falloff); });
    const std::optional<Brush::Falloff> falloff = named<Brush::Falloff>(FALLOFFS, shape);
    if (!falloff) {
        return v3d::type::fail(shape + " is not a falloff, which is smooth, linear or constant");
    }
    made.brush.kind = *kind;
    made.brush.falloff = *falloff;
    made.brush.radius = static_cast<float>(arguments->number("radius", [&held]() { return script::decimal(held.brush.radius); }));
    made.brush.strength = static_cast<float>(arguments->number("strength", [&held]() { return script::decimal(held.brush.strength); }));
    if (arguments->has("through")) {
        made.brush.through = arguments->boolean("through", {});
    }
    if (arguments->has("weight")) {
        made.brush.weight = static_cast<float>(arguments->number("weight", {}));
    }

    if (arguments->has("mirror")) {
        const std::string axis = arguments->text("mirror", {});
        if (axis.empty()) {
            made.mirror.reset();
        } else if (axis == "x" || axis == "y" || axis == "z") {
            glm::vec3 normal(0.0F);
            normal[axis.front() - 'x'] = 1.0F;
            made.mirror.emplace().set(normal, static_cast<float>(arguments->number("offset", []() { return 0.0; })));
        } else {
            return v3d::type::fail(axis + " is not an axis, which is x, y or z");
        }
    }
    if (arguments->has("limit")) {
        const int limit = arguments->integer("limit", {});
        if (limit < 0) {
            return v3d::type::fail("the limit is 0 or more");
        }
        // 0 is no limit
        made.limit = limit == 0 ? std::nullopt : std::optional(static_cast<std::size_t>(limit));
    }
    if (arguments->has("locked")) {
        made.locked = arguments->names("locked", {});
    }
    if (arguments->has("normalize")) {
        made.whole = arguments->boolean("normalize", {});
    }
    return made;
}

/**
 **/
std::expected<std::optional<Eye>, v3d::type::Failure> BrushCommands::eye(script::Arguments* arguments) {
    const bool parallel = arguments->has("toward");
    if (parallel && arguments->has("eye")) {
        return v3d::type::fail("a stroke is seen from an eye or toward a direction, and not both");
    }
    if (!parallel && !arguments->has("eye")) {
        return std::nullopt;
    }
    const Eye made{ .at = arguments->vector(parallel ? "toward" : "eye", {}), .parallel = parallel };
    if (parallel && made.at == glm::vec3(0.0F)) {
        return v3d::type::fail("the direction toward the eye has a length");
    }
    return made;
}

/**
 **/
Ran BrushCommands::set(script::Arguments* arguments) const {
    tool::WeightBrush& brush = *parts_.tools.brush;
    const bool chosen = arguments->has("radius");
    const std::expected<command::weight::Painting, v3d::type::Failure> made = painting(brush.painting(), arguments);
    if (!made) {
        return parts_.reporter.refuse("set brush: " + made.error().reason);
    }
    if (const auto checked = made->brush.check(); !checked) {
        return parts_.reporter.refuse("set brush: " + checked.error().reason);
    }
    brush.painting(*made, chosen);
    return {};
}

/**
 **/
Ran BrushCommands::show(script::Arguments* arguments) const {
    if (!arguments->has("group") && !arguments->has("limit")) {
        return parts_.reporter.refuse("show weights: a group or a limit is given");
    }
    view::weight::Shown shown = *parts_.tools.weights;
    if (arguments->has("limit")) {
        const int limit = arguments->integer("limit", {});
        if (limit < 0) {
            return parts_.reporter.refuse("show weights: the limit is 0 or more");
        }
        shown.limit = static_cast<unsigned int>(limit);
    }
    if (arguments->has("group")) {
        shown.group = arguments->text("group", {});
        const bool held = shown.group.empty() || std::ranges::any_of(parts_.document->scene()->items(),
            [&shown](const boost::shared_ptr<scene::item::Item>& item) { return holds(item, shown.group); });
        if (!held) {
            return parts_.reporter.refuse("show weights: no mesh has a weight group called " + shown.group);
        }
    }
    *parts_.tools.weights = shown;
    std::string said = shown.group.empty() ? "no weight group is chosen" : "the views that show weights show those in " + shown.group;
    said += shown.limit == 0 ? "" : ", and mark a point in more than " + document::counted(shown.limit, "group", "groups");
    return parts_.reporter.report(document::Done{ .message = said, .undoable = false });
}

};  // namespace v3d::editor::app::rig
