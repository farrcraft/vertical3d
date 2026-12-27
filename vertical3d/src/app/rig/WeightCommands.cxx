/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WeightCommands.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Mirroring.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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
 * The parameters that say which points a command changes and which groups it leaves alone.
 * @param own the command's own, which come after the item
 **/
std::vector<script::Parameter> weighing(const std::vector<script::Parameter>& own) {
    std::vector<script::Parameter> taken{ { "item", Type::Item }, { "parts", Type::Parts } };
    taken.insert(taken.end(), own.begin(), own.end());
    taken.push_back({ "locked", Type::Texts });
    return taken;
}

/**
 * A text argument, or an empty one when it was left out, which fills nothing.
 **/
std::string given(script::Arguments* arguments, std::string_view name) {
    return arguments->has(name) ? arguments->text(name, []() { return std::string(); }) : std::string();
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
std::expected<std::string, v3d::type::Failure> group(const scene::item::Mesh& mesh, script::Arguments* arguments, const std::string& what) {
    const std::vector<std::string>& groups = mesh.geometry()->groups();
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
    // a half edge names the vertex it ends at, and the one before it ends where it starts
    std::vector<v3d::brep::Index> starts(mesh.edgeCount(), v3d::brep::INVALID_ID);
    for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
        if (const v3d::brep::Index next = mesh.edge(edge)->next(); next < starts.size()) {
            starts[next] = mesh.edge(edge)->vertex();
        }
    }
    std::vector<v3d::brep::Index> points;
    for (const script::Part& part : parts) {
        for (v3d::brep::Index index = part.first; index <= part.last; index++) {
            if (part.kind == scene::item::Component::Vertex) {
                points.push_back(index);
            } else if (part.kind == scene::item::Component::Edge) {
                points.push_back(mesh.edge(index)->vertex());
                points.push_back(starts[index]);
            } else {
                for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, index)) {
                    points.push_back(mesh.edge(edge)->vertex());
                }
            }
        }
    }
    std::ranges::sort(points);
    const auto repeated = std::ranges::unique(points);
    points.erase(repeated.begin(), repeated.end());
    std::erase_if(points, [&mesh](v3d::brep::Index point) { return point >= mesh.vertexCount(); });
    return points;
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
    table->script("weight::add_group", { { "item", Type::Item }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return changed(arguments, "add weight group", [arguments](const Subject& subject) { return command::weight::addGroup(subject, given(arguments, "name")); });
    });
    table->script("weight::rename_group", { { "item", Type::Item }, { "group", Type::Text }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return grouped(arguments, "rename weight group", [arguments](const Subject& subject, const std::string& group) {
            return command::weight::renameGroup(subject, { .group = group, .name = given(arguments, "name") });
        });
    });
    table->script("weight::reorder_group", { { "item", Type::Item }, { "group", Type::Text }, { "place", Type::Integer } },
        [this](script::Arguments* arguments) {
            return grouped(arguments, "reorder weight group", [arguments](const Subject& subject, const std::string& group) -> Made {
                const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
                if (place < 0) {
                    return v3d::type::fail("reorder weight group: a place is given, from 0 for the first");
                }
                return command::weight::reorderGroup(subject, group, static_cast<std::size_t>(place));
            });
        });
    table->script("weight::remove_group", { { "item", Type::Item }, { "group", Type::Text } }, [this](script::Arguments* arguments) {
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
                return points(*subject.mesh, arguments, what).and_then([&](const command::weight::Points& points) {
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
        const int count = arguments->has("count") ? arguments->integer("count", []() { return 0; }) : 0;
        if (count < 1) {
            return parts_.reporter.refuse("limit weights: a count of at least 1 is given");
        }
        return weighed(arguments, "limit weights", [count](const Subject& subject, const command::weight::Points& points) {
            return command::weight::limit(subject, points, static_cast<std::size_t>(count));
        });
    });
    table->script("weight::prune", weighing({ { "below", Type::Number }, { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) -> Ran {
        if (!arguments->has("below")) {
            return parts_.reporter.refuse("prune weights: the argument below is given");
        }
        return weighed(arguments, "prune weights", [arguments](const Subject& subject, const command::weight::Points& points) {
            return command::weight::prune(subject, points, number(arguments, "below"));
        });
    });
    // groups left out weigh every group the skin binds that is not locked, so they are not filled
    table->script("weight::automatic", weighing({ { "deformer", Type::Text }, { "groups", Type::Texts }, { "resolution", Type::Integer },
        { "falloff", Type::Number } }), [this](script::Arguments* arguments) {
            return weighed(arguments, "weigh by joints", [arguments](const Subject& subject, const command::weight::Points& points) {
                return command::skin::automatic({ .scene = subject.scene, .mesh = subject.mesh, .deformer = skin(*subject.mesh, arguments) },
                    { .points = points.points, .groups = arguments->has("groups") ? arguments->names("groups", {}) : std::vector<std::string>(),
                        .locked = points.locked, .spread = spread(arguments) });
            });
        });
    // a group left out smooths every group that is not locked, so it is not filled
    table->script("weight::smooth", weighing({ { "group", Type::Text }, { "strength", Type::Number }, { "normalize", Type::Boolean } }),
        [this](script::Arguments* arguments) {
            return weighed(arguments, "smooth weights", [arguments](const Subject& subject, const command::weight::Points& points) -> Made {
                const std::string group = given(arguments, "group");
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
            command::weight::Mirroring mirroring{ .from = given(arguments, "from"), .to = given(arguments, "to"), .plane = {} };
            mirroring.plane.set(normal, static_cast<float>(arguments->number("offset", []() { return 0.0; })));
            return weighed(arguments, "mirror weights", [&mirroring](const Subject& subject, const command::weight::Points& points) {
                return command::weight::mirror(subject, points, mirroring);
            });
        });
    table->script("weight::copy", weighing({ { "from", Type::Item }, { "normalize", Type::Boolean } }), [this](script::Arguments* arguments) -> Ran {
        const std::string named = given(arguments, "from");
        const boost::shared_ptr<scene::item::Mesh> from = scene::item::as<scene::item::Mesh>(parts_.document->scene()->named(named));
        if (!from) {
            return parts_.reporter.refuse(named.empty() ? "copy weights: the mesh to copy from is given" : "copy weights: there is no mesh called " + named);
        }
        return weighed(arguments, "copy weights", [&from](const Subject& subject, const command::weight::Points& points) {
            return command::weight::copyFrom(subject, points, from);
        });
    });
}

/**
 **/
void WeightCommands::registerSelections(CommandTable* table) const {
    table->script("select::weight_group", { { "item", Type::Item }, { "group", Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(mesh(arguments, "select weight group").and_then([&](const boost::shared_ptr<scene::item::Mesh>& mesh) {
            return group(*mesh, arguments, "select weight group").and_then([&](const std::string& named) {
                return command::weight::Change::placeOf(*mesh, named).transform_error([](const v3d::type::Failure& failure) {
                    return v3d::type::Failure{ .reason = "select weight group: " + failure.reason, .place = {} };
                }).and_then([&](v3d::brep::Index place) {
                    return select(mesh, "in " + named, [place](const v3d::brep::BRep& geometry, v3d::brep::Index point) {
                        return v3d::brep::weight::weightOf(geometry, point, place) > 0.0F;
                    });
                });
            });
        }));
    });
    table->script("select::unweighted", { { "item", Type::Item } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(mesh(arguments, "select unweighted points").and_then([&](const boost::shared_ptr<scene::item::Mesh>& mesh) {
            return select(mesh, "in no weight group", [](const v3d::brep::BRep& geometry, v3d::brep::Index point) {
                const auto* lists = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
                return lists == nullptr || (*lists)[point].empty();
            });
        }));
    });
}

/**
 **/
Ran WeightCommands::changed(script::Arguments* arguments, const std::string& what, const Edit& edit) const {
    return parts_.reporter.report(mesh(arguments, what).and_then([&](const boost::shared_ptr<scene::item::Mesh>& mesh) {
        return parts_.document->weigh(edit({ .scene = parts_.document->scene(), .mesh = mesh }));
    }));
}

/**
 **/
Ran WeightCommands::grouped(script::Arguments* arguments, const std::string& what, const GroupEdit& edit) const {
    return changed(arguments, what, [&](const Subject& subject) {
        return group(*subject.mesh, arguments, what).and_then([&](const std::string& named) { return edit(subject, named); });
    });
}

/**
 **/
Ran WeightCommands::weighed(script::Arguments* arguments, const std::string& what, const Weigh& edit) const {
    return changed(arguments, what, [&](const Subject& subject) {
        return points(*subject.mesh, arguments, what).and_then([&](const command::weight::Points& points) { return edit(subject, points); });
    });
}

/**
 **/
document::Outcome WeightCommands::select(const boost::shared_ptr<scene::item::Mesh>& mesh, const std::string& where, const Wanted& wanted) const {
    const v3d::brep::BRep& geometry = *mesh->geometry();
    scene::Scene& scene = *parts_.document->scene();
    // a change of mask deselects every part, so it goes first
    parts_.tools.selectMask(selection::SelectMask::Vertex);
    scene.deselect();
    mesh->selected(true);
    std::size_t found = 0;
    for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
        if (wanted(geometry, point)) {
            scene.components().select(mesh->id(), scene::item::Component::Vertex, point, true);
            found++;
        }
    }
    return document::Done{ .message = "selected " + document::counted(found, "vertex", "vertices") + " of " + mesh->name() + " " + where };
}

/**
 **/
WeightCommands::Meshed WeightCommands::mesh(script::Arguments* arguments, const std::string& what) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
    const std::vector<std::string> parts = arguments->has("parts") ? arguments->names("parts", {}) : std::vector<std::string>();
    const std::optional<script::Part> first = parts.empty() ? std::nullopt : script::part(parts.front());
    if (!arguments->has("item") && !first && selected.size() != 1) {
        return v3d::type::fail(what + ": weights are one mesh's. Name the item or select it alone");
    }
    const std::string named = arguments->text("item", [&]() { return first ? first->item : selected.front()->name(); });
    const boost::shared_ptr<scene::item::Item> item = scene.named(named);
    if (!item) {
        return v3d::type::fail(what + ": there is no item called " + named);
    }
    boost::shared_ptr<scene::item::Mesh> found = scene::item::as<scene::item::Mesh>(item);
    if (!found) {
        return v3d::type::fail(what + ": " + named + " is not a mesh");
    }
    return found;
}

/**
 **/
std::expected<command::weight::Points, v3d::type::Failure> WeightCommands::points(const scene::item::Mesh& mesh, script::Arguments* arguments,
    const std::string& what) const {
    const scene::Scene& scene = *parts_.document->scene();
    const v3d::brep::BRep& geometry = *mesh.geometry();
    if (geometry.vertexCount() == 0) {
        return v3d::type::fail(what + ": " + mesh.name() + " has no vertices");
    }
    const std::vector<std::string> named = arguments->names("parts", [&]() {
        const std::vector<std::string> chosen = script::selectedParts(scene, { scene.item(mesh.id()) });
        const v3d::brep::Index last = static_cast<v3d::brep::Index>(geometry.vertexCount() - 1);
        return chosen.empty() ? std::vector<std::string>{ script::text({ .item = mesh.name(), .first = 0, .last = last }) } : chosen;
    });
    if (named.empty()) {
        return v3d::type::fail(what + ": no parts are given");
    }
    const auto parts = partsOf(scene, mesh, named);
    if (!parts) {
        return v3d::type::fail(what + ": " + parts.error().reason);
    }
    return command::weight::Points{ .points = pointsOf(geometry, *parts), .locked = arguments->has("locked") ? arguments->names("locked", {}) :
        std::vector<std::string>(), .whole = !arguments->has("normalize") || arguments->boolean("normalize", {}) };
}

};  // namespace v3d::editor::app::rig
