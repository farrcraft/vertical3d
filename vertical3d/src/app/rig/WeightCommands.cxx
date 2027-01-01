/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WeightCommands.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Mirroring.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/command/weight/Reach.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app::rig {

namespace {

using script::Type;

/**
 * How far weights are smoothed when a command does not say: half the way to the average.
 **/
constexpr double SMOOTHING = 0.5;

/**
 * How many groups a point is left in when a command does not say, which is all an exported file
 * keeps.
 **/
constexpr int INFLUENCES = 4;

/**
 * The weight a point is taken out of a group below, when a command does not say.
 **/
constexpr double SLIGHT = 0.01;

/**
 * The parameters that say which mesh a command acts on.
 * @param own the command's own, which come after what names the mesh and before the figure's skin
 **/
std::vector<script::Parameter> meshed(const std::vector<script::Parameter>& own) {
    std::vector<script::Parameter> taken{ { "item", Type::Item }, { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } };
    taken.insert(taken.end(), own.begin(), own.end());
    taken.push_back({ "skin", Type::Text });
    return taken;
}

/**
 * The parameters that say which points a command changes and which groups it leaves alone.
 * @param own the command's own, which come after the points
 **/
std::vector<script::Parameter> weighing(const std::vector<script::Parameter>& own) {
    std::vector<script::Parameter> taken{ { "parts", Type::Parts }, { "points", Type::Integers } };
    taken.insert(taken.end(), own.begin(), own.end());
    taken.push_back({ "locked", Type::Texts });
    return meshed(taken);
}

/**
 * Whether a command was given any of some parameters.
 **/
bool hasAny(const script::Arguments& arguments, const std::vector<std::string>& names) {
    return std::ranges::any_of(names, [&arguments](const std::string& name) { return arguments.has(name); });
}

/**
 * A number a command has checked it was given.
 **/
float number(script::Arguments* arguments, std::string_view name) {
    return static_cast<float>(arguments->number(name, []() { return 0.0; }));
}

/**
 * The weight group a command names, or the mesh's only one, which then fills the parameter.
 * @param what what the command is called, which begins a refusal
 **/
std::expected<std::string, v3d::type::Failure> group(const command::weight::Target& mesh, script::Arguments* arguments, const std::string& what) {
    const boost::shared_ptr<const v3d::brep::BRep> geometry = mesh.geometry().value();
    const std::vector<std::string>& groups = geometry->groups();
    if (!arguments->has("group") && groups.size() != 1) {
        return v3d::type::fail(what + ": " + mesh.name() + (groups.empty() ? " has no weight group" : " has several weight groups. Name one"));
    }
    return arguments->text("group", [&groups]() { return groups.front(); });
}

/**
 * The points of the parts a script names, of any kind a mesh has, rising and each once. Each part
 * is one the mesh holds.
 **/
std::vector<v3d::brep::Index> pointsOf(const v3d::brep::BRep& mesh, const std::vector<script::Part>& parts) {
    command::weight::Reach reach;
    for (const script::Part& part : parts) {
        std::vector<v3d::brep::Index>& ends = part.kind == scene::item::Component::Edge ? reach.edges : reach.faces;
        std::vector<v3d::brep::Index>& each = part.kind == scene::item::Component::Vertex ? reach.vertices : ends;
        for (v3d::brep::Index index = part.first; index <= part.last; index++) {
            each.push_back(index);
        }
    }
    return reach.points(mesh);
}

/**
 * A part of a mesh, from the text a script names it by, or why it is not one.
 **/
std::expected<script::Part, v3d::type::Failure> partOf(const scene::Scene& scene, const scene::item::Mesh& mesh, const std::string& named) {
    const std::optional<script::Part> part = script::part(named);
    const std::optional<std::string> problem = script::refusal(scene, { named }, part ? part->kind : scene::item::Component::Vertex);
    if (problem || !part) {
        return v3d::type::fail(problem.value_or(named + " is not a part"));
    }
    if (part->item != mesh.name()) {
        return v3d::type::fail(named + " is not a part of " + mesh.name());
    }
    return *part;
}

/**
 * The parts of a mesh a script names, or why one is not a part of it.
 **/
std::expected<std::vector<script::Part>, v3d::type::Failure> partsOf(const scene::Scene& scene, const scene::item::Mesh& mesh,
    const std::vector<std::string>& named) {
    std::vector<script::Part> parts;
    for (const std::string& each : named) {
        const std::expected<script::Part, v3d::type::Failure> part = partOf(scene, mesh, each);
        if (!part) {
            return std::unexpected(part.error());
        }
        parts.push_back(*part);
    }
    return parts;
}

};  // namespace

/**
 **/
WeightCommands::WeightCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void WeightCommands::registerCommands(CommandTable* table) const {
    registerGroups(table);
    registerWeights(table);
    registerSurfaces(table);
    registerSelections(table);
}

/**
 **/
void WeightCommands::registerGroups(CommandTable* table) const {
    table->script("weight::add_group", meshed({ { "name", Type::Text } }), [this](script::Arguments* arguments) {
        return changed(arguments, "add weight group", [arguments](const Subject& subject) { return command::weight::addGroup(subject, textOf(arguments, "name")); });
    });
    table->script("weight::rename_group", meshed({ { "group", Type::Text }, { "name", Type::Text } }), [this](script::Arguments* arguments) {
        return grouped(arguments, "rename weight group", [arguments](const Subject& subject, const std::string& group) {
            return command::weight::renameGroup(subject, { .group = group, .name = textOf(arguments, "name") });
        });
    });
    table->script("weight::reorder_group", meshed({ { "group", Type::Text }, { "place", Type::Integer } }),
        [this](script::Arguments* arguments) {
            return grouped(arguments, "reorder weight group", [arguments](const Subject& subject, const std::string& group) -> Made {
                const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
                if (place < 0) {
                    return v3d::type::fail("reorder weight group: a place is given, from 0 for the first");
                }
                return command::weight::reorderGroup(subject, group, static_cast<std::size_t>(place));
            });
        });
    table->script("weight::remove_group", meshed({ { "group", Type::Text } }), [this](script::Arguments* arguments) {
        return grouped(arguments, "remove weight group",
            [](const Subject& subject, const std::string& group) { return command::weight::removeGroup(subject, group); });
    });
}

/**
 **/
void WeightCommands::byNumber(CommandTable* table, const std::string& name, const std::string& number, const std::string& what,
    const Number& edit) const {
    table->script(name, weighing({ { "group", Type::Text }, { number, Type::Number }, { "normalize", Type::Boolean } }),
        [this, number, what, edit](script::Arguments* arguments) -> Ran {
            if (!arguments->has(number)) {
                return parts_.reporter.refuse(what + ": the argument " + number + " is given");
            }
            return grouped(arguments, what, [&](const Subject& subject, const std::string& group) {
                return points(subject, arguments, what).and_then([&](const command::weight::Points& points) {
                    return edit(subject, points, group, rig::number(arguments, number));
                });
            });
        });
}

/**
 **/
void WeightCommands::registerWeights(CommandTable* table) const {
    byNumber(table, "weight::set", "weight", "set weights", command::weight::set);
    byNumber(table, "weight::add", "amount", "add to weights", command::weight::add);
    byNumber(table, "weight::scale", "factor", "scale weights", command::weight::scale);
    table->script("weight::normalize", weighing({}), [this](script::Arguments* arguments) {
        return weighed(arguments, "normalize weights", command::weight::normalize);
    });
    table->script("weight::limit", weighing({ { "count", Type::Integer }, { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) -> Ran {
        const int count = arguments->integer("count", []() { return INFLUENCES; });
        if (count < 1) {
            return parts_.reporter.refuse("limit weights: a count of at least 1 is given");
        }
        return weighed(arguments, "limit weights", [count](const Subject& subject, const command::weight::Points& points) {
            return command::weight::limit(subject, points, static_cast<std::size_t>(count));
        });
    });
    table->script("weight::prune", weighing({ { "below", Type::Number }, { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) {
        return weighed(arguments, "prune weights", [arguments](const Subject& subject, const command::weight::Points& points) {
            return command::weight::prune(subject, points, static_cast<float>(arguments->number("below", []() { return SLIGHT; })));
        });
    });
    // groups left out weigh every group the skin binds that is not locked, so they are not filled
    table->script("weight::automatic", weighing({ { "deformer", Type::Text }, { "groups", Type::Texts }, { "resolution", Type::Integer },
        { "falloff", Type::Number } }), [this](script::Arguments* arguments) {
            return weighed(arguments, "weigh by joints", [arguments](const Subject& subject, const command::weight::Points& points) {
                return automatic(subject, points, arguments);
            });
        });
    // a group left out smooths every group that is not locked, so it is not filled
    table->script("weight::smooth", weighing({ { "group", Type::Text }, { "strength", Type::Number }, { "normalize", Type::Boolean } }),
        [this](script::Arguments* arguments) {
            return weighed(arguments, "smooth weights", [arguments](const Subject& subject, const command::weight::Points& points) -> Made {
                const std::string group = textOf(arguments, "group");
                if (arguments->has("group") && group.empty()) {
                    return v3d::type::fail("smooth weights: the name of a weight group is not empty");
                }
                const float strength = static_cast<float>(arguments->number("strength", []() { return SMOOTHING; }));
                return command::weight::smooth(subject, points, group, strength);
            });
        });
}

/**
 **/
void WeightCommands::registerSurfaces(CommandTable* table) const {
    table->script("weight::mirror", weighing({ { "from", Type::Text }, { "to", Type::Text }, { "axis", Type::Text }, { "offset", Type::Number },
        { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) -> Ran {
            if (!arguments->has("from")) {
                return parts_.reporter.refuse("mirror weights: the group to mirror from is given");
            }
            const std::string axis = arguments->text("axis", []() { return std::string("x"); });
            if (axis != "x" && axis != "y" && axis != "z") {
                return parts_.reporter.refuse("mirror weights: " + axis + " is not an axis, which is x, y or z");
            }
            glm::vec3 normal(0.0F);
            normal[axis.front() - 'x'] = 1.0F;
            command::weight::Mirroring mirroring{ .from = textOf(arguments, "from"), .to = textOf(arguments, "to"), .plane = {} };
            mirroring.plane.set(normal, static_cast<float>(arguments->number("offset", []() { return 0.0; })));
            return weighed(arguments, "mirror weights", [&mirroring](const Subject& subject, const command::weight::Points& points) {
                return command::weight::mirror(subject, points, mirroring);
            });
        });
    table->script("weight::copy", weighing({ { "from", Type::Item }, { "from_slot", Type::Text }, { "from_region", Type::Text }, { "from_skin", Type::Text },
        { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) {
            return parts_.reporter.report(source(arguments, "copy weights").and_then([&](const Subject& from) {
                return target(arguments, "copy weights").and_then([&](const Subject& subject) {
                    return parts_.document->weigh(points(subject, arguments, "copy weights").and_then([&](const command::weight::Points& points) {
                        return command::weight::copyFrom(subject, points, from);
                    }));
                });
            }));
        });
}

/**
 **/
void WeightCommands::registerSelections(CommandTable* table) const {
    table->script("select::weight_group", meshed({ { "group", Type::Text } }), [this](script::Arguments* arguments) {
        const std::string what = "select weight group";
        return parts_.reporter.report(target(arguments, what).and_then([&](const Subject& subject) {
            return group(subject, arguments, what).and_then([&](const std::string& named) {
                const boost::shared_ptr<const v3d::brep::BRep> geometry = subject.geometry().value();
                return subject.placeOf(*geometry, named).transform_error([&what](const v3d::type::Failure& failure) {
                    return v3d::type::Failure{ .reason = what + ": " + failure.reason, .place = {} };
                }).and_then([&](v3d::brep::Index place) {
                    Points held;
                    for (v3d::brep::Index point = 0; point < geometry->vertexCount(); point++) {
                        if (v3d::brep::weight::weightOf(*geometry, point, place) > 0.0F) {
                            held.push_back(point);
                        }
                    }
                    return select(subject, "in " + named, held);
                });
            });
        }));
    });
    table->script("select::unweighted", meshed({}), [this](script::Arguments* arguments) {
        return parts_.reporter.report(target(arguments, "select unweighted points").and_then([&](const Subject& subject) {
            return select(subject, subject.part ? "in no weight group that follows a joint" : "in no weight group", subject.unweighted());
        }));
    });
}

/**
 **/
Ran WeightCommands::changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const {
    return parts_.reporter.report(target(arguments, what).and_then([&](const Subject& subject) { return parts_.document->weigh(edit(subject)); }));
}

/**
 **/
Ran WeightCommands::grouped(script::Arguments* arguments, const std::string& what, const GroupEdit& edit) const {
    return changed(arguments, what, [&](const Subject& subject) {
        return group(subject, arguments, what).and_then([&](const std::string& named) { return edit(subject, named); });
    });
}

/**
 **/
Ran WeightCommands::weighed(script::Arguments* arguments, const std::string& what, const Weigh& edit) const {
    return changed(arguments, what, [&](const Subject& subject) {
        return points(subject, arguments, what).and_then([&](const command::weight::Points& points) { return edit(subject, points); });
    });
}

/**
 **/
WeightCommands::Made WeightCommands::automatic(const Subject& subject, const command::weight::Points& points, script::Arguments* arguments) {
    if (subject.part && arguments->has("deformer")) {
        return v3d::type::fail("weigh by joints: " + subject.name() + " is a mesh of a figure, which has no deformer to name");
    }
    const std::string deformer = subject.part ? std::string() : skin(*subject.mesh, arguments);
    const command::skin::Weighing weighing{ .points = points.points, .groups = textsOf(arguments, "groups"), .locked = points.locked,
        .spread = spread(arguments) };
    if (subject.part) {
        return command::weight::Change::of(command::figure::mesh::automatic(*subject.part, weighing));
    }
    return command::skin::automatic({ .scene = subject.scene, .mesh = subject.mesh, .deformer = deformer }, weighing);
}

/**
 **/
document::Outcome WeightCommands::select(const Subject& subject, const std::string& where, const Points& wanted) const {
    scene::Scene& scene = *parts_.document->scene();
    // a change of mask deselects every part, so it goes first
    parts_.tools.selectMask(selection::SelectMask::Vertex);
    scene.deselect();
    unsigned int item = 0;
    v3d::brep::Index first = 0;
    if (subject.part) {
        const scene::item::flat::Attachment& attachment = *subject.attachment().value();
        const scene::item::flat::Setup& setup = subject.part->figure->setup();
        parts_.tools.slots->click(&scene, { .slot = attachment.slot, .attachment = attachment.id }, false);
        first = scene::item::flat::outline::firstPoint(setup, static_cast<std::size_t>(&attachment - setup.attachments.data()));
        item = subject.part->figure->id();
    } else {
        subject.mesh->selected(true);
        item = subject.mesh->id();
    }
    for (const v3d::brep::Index point : wanted) {
        scene.components().select(item, scene::item::Component::Vertex, first + point, true);
    }
    const std::string count = subject.part ? document::counted(wanted.size(), "point", "points") : document::counted(wanted.size(), "vertex", "vertices");
    return document::Done{ .message = "selected " + count + " of " + subject.name() + " " + where };
}

/**
 **/
WeightCommands::Aimed WeightCommands::target(script::Arguments* arguments, const std::string& what) const {
    const scene::Scene& scene = *parts_.document->scene();
    const bool item = hasAny(*arguments, { "item", "parts" });
    bool part = hasAny(*arguments, { "figure", "slot", "region", "points", "skin" });
    if (item && part) {
        return v3d::type::fail(what + ": a mesh item is named, and so is a mesh of a figure. Name one");
    }
    if (!item && !part) {
        const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
        const bool chosen = !chosenSlots(scene, *parts_.tools.slots).empty();
        if (chosen && !selected.empty()) {
            return v3d::type::fail(what + ": the mesh " + selected.front()->name() + " and a slot of a figure are both selected. Name the item or the figure");
        }
        const scene::Items items = scene.selection();
        part = chosen || (selected.empty() && !items.empty() && scene::figureWith(scene, items.front()));
    }
    return (part ? regionNamed(*parts_.document, *parts_.tools.slots, arguments, what).transform([](const command::figure::Change::Subject& named) {
        return Subject{ .scene = named.scene, .part = named };
    }) : WeightCommands::item(arguments, what)).and_then([&what](const Subject& subject) -> Aimed {
        if (const auto geometry = subject.geometry(); !geometry) {
            return v3d::type::fail(what + ": " + geometry.error().reason);
        }
        return subject;
    });
}

/**
 **/
WeightCommands::Aimed WeightCommands::item(script::Arguments* arguments, const std::string& what) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
    const std::vector<std::string> parts = textsOf(arguments, "parts");
    const std::optional<script::Part> first = parts.empty() ? std::nullopt : script::part(parts.front());
    if (!arguments->has("item") && !first && selected.size() != 1) {
        return v3d::type::fail(what + ": weights are one mesh's. Name the item or select it alone");
    }
    const std::string named = arguments->text("item", [&]() { return first ? first->item : selected.front()->name(); });
    const boost::shared_ptr<scene::item::Item> item = scene.named(named);
    if (!item) {
        return v3d::type::fail(what + ": there is no item called " + named);
    }
    const boost::shared_ptr<scene::item::Mesh> found = scene::item::as<scene::item::Mesh>(item);
    if (!found) {
        return v3d::type::fail(what + ": " + named + " is not a mesh");
    }
    return Subject{ .scene = parts_.document->scene(), .mesh = found };
}

/**
 **/
WeightCommands::Aimed WeightCommands::source(script::Arguments* arguments, const std::string& what) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::string named = textOf(arguments, "from");
    if (named.empty()) {
        return v3d::type::fail(what + ": the mesh to copy from is given");
    }
    const boost::shared_ptr<scene::item::Item> item = scene.named(named);
    if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item)) {
        if (hasAny(*arguments, { "from_slot", "from_region", "from_skin" })) {
            return v3d::type::fail(what + ": " + named + " is a mesh item, which has no slot");
        }
        return Subject{ .scene = parts_.document->scene(), .mesh = mesh };
    }
    if (!item || !scene::figureWith(scene, item)) {
        return v3d::type::fail(what + ": there is no mesh called " + named);
    }
    boost::json::object given{ { "figure", named } };
    for (const std::string name : { "slot", "region", "skin" }) {
        if (arguments->has("from_" + name)) {
            given[name] = textOf(arguments, "from_" + name);
        }
    }
    script::Arguments names(given);
    // the slot that is chosen is the one copied to
    return regionNamed(*parts_.document, selection::ChosenSlots(), &names, what).transform([arguments](const command::figure::Change::Subject& found) {
        std::ignore = arguments->text("from_slot", [&found]() { return found.slot; });
        std::ignore = arguments->text("from_region", [&found]() { return found.region; });
        return Subject{ .scene = found.scene, .part = found };
    });
}

/**
 **/
std::expected<command::weight::Points, v3d::type::Failure> WeightCommands::points(const Subject& subject, script::Arguments* arguments,
    const std::string& what) const {
    if (subject.geometry().value()->vertexCount() == 0) {
        return v3d::type::fail(what + ": " + subject.name() + " has no vertices");
    }
    const std::expected<Points, v3d::type::Failure> found = subject.part ? numbersOf(subject, arguments) : partsOf(subject, arguments);
    if (!found) {
        return v3d::type::fail(what + ": " + found.error().reason);
    }
    return command::weight::Points{ .points = *found, .locked = textsOf(arguments, "locked"),
        .whole = !arguments->has("normalize") || arguments->boolean("normalize", {}) };
}

/**
 **/
std::expected<WeightCommands::Points, v3d::type::Failure> WeightCommands::partsOf(const Subject& subject, script::Arguments* arguments) const {
    const scene::Scene& scene = *parts_.document->scene();
    const scene::item::Mesh& mesh = *subject.mesh;
    const v3d::brep::BRep& geometry = *mesh.geometry();
    const std::vector<std::string> named = arguments->names("parts", [&]() {
        const std::vector<std::string> chosen = script::selectedParts(scene, { scene.item(mesh.id()) });
        const v3d::brep::Index last = static_cast<v3d::brep::Index>(geometry.vertexCount() - 1);
        return chosen.empty() ? std::vector<std::string>{ script::text({ .item = mesh.name(), .first = 0, .last = last }) } : chosen;
    });
    if (named.empty()) {
        return v3d::type::fail("no parts are given");
    }
    return rig::partsOf(scene, mesh, named).transform([&geometry](const std::vector<script::Part>& parts) { return pointsOf(geometry, parts); });
}

/**
 **/
std::expected<WeightCommands::Points, v3d::type::Failure> WeightCommands::numbersOf(const Subject& subject, script::Arguments* arguments) {
    const std::vector<int> named = arguments->integers("points", [&subject]() {
        const Points chosen = subject.selected();
        std::vector<int> numbers(chosen.begin(), chosen.end());
        if (numbers.empty()) {
            numbers.resize(subject.geometry().value()->vertexCount());
            std::iota(numbers.begin(), numbers.end(), 0);
        }
        return numbers;
    });
    if (named.empty()) {
        return v3d::type::fail("no points are given");
    }
    std::set<v3d::brep::Index> found;
    for (const int point : named) {
        if (point < 0) {
            return v3d::type::fail("the first point is point 0");
        }
        found.insert(static_cast<v3d::brep::Index>(point));
    }
    return Points(found.begin(), found.end());
}

};  // namespace v3d::editor::app::rig
