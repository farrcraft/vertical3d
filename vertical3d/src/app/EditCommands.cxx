/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "EditCommands.h"

#include <api/animation/Curve.h>
#include <api/engine/Settings.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Keys.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/command/Uvs.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/CurveKey.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app {

namespace {

using Slots = std::vector<scene::item::flat::SlotSet>;
using Taken = std::pair<scene::Items, Slots>;

/**
 * The rotation order a command's "order" names.
 * @return the order, or why the name is not one, which it has not reported
 **/
std::expected<scene::item::Item::Order, v3d::type::Failure> order(script::Arguments* arguments) {
    std::string orders;
    for (const scene::item::Item::Order each : scene::item::Item::ORDERS) {
        orders += (orders.empty() ? "" : ", ") + std::string(scene::item::name(each));
    }
    if (!arguments->has("order")) {
        return v3d::type::fail("rotation order: an order is named by its axes, one of " + orders);
    }
    const std::string named = arguments->text("order", []() { return std::string(); });
    const std::optional<scene::item::Item::Order> found = scene::item::orderNamed(named);
    if (!found) {
        return v3d::type::fail("rotation order: " + named + " is not an order, which is one of " + orders);
    }
    return *found;
}

/**
 * The interpolation a command's "interpolation" names.
 * @param what what the command does, which begins the refusal
 * @return the interpolation, or why the name is not one, which it has not reported
 **/
std::expected<v3d::animation::Curve::Interpolation, v3d::type::Failure> interpolation(script::Arguments* arguments, const std::string& what) {
    std::string names;
    for (const v3d::animation::Curve::Interpolation each : command::INTERPOLATIONS) {
        names += (names.empty() ? "" : ", ") + std::string(command::name(each));
    }
    if (!arguments->has("interpolation")) {
        return v3d::type::fail(what + ": an interpolation is named, one of " + names);
    }
    const std::string named = arguments->text("interpolation", []() { return std::string(); });
    const std::optional<v3d::animation::Curve::Interpolation> found = command::interpolationNamed(named);
    if (!found) {
        return v3d::type::fail(what + ": " + named + " is not an interpolation, which is one of " + names);
    }
    return *found;
}

/**
 * The keys a command's "items", "path" and "frame" name, or the key chosen in the graph editor
 * when it names none, which then fills all three. Items left out are the selection, a frame left
 * out is the current frame, and a path left out names every curve keyed on the frame.
 * @return the keys, or why there are none, which it has not reported
 **/
std::expected<std::vector<scene::CurveKey>, v3d::type::Failure> curveKeys(const EditCommands::Parts& parts, script::Arguments* arguments) {
    const scene::Scene& scene = *parts.document->scene();
    const bool named = arguments->has("items") || arguments->has("path") || arguments->has("frame");
    if (!named) {
        const std::optional<scene::CurveKey> chosen = parts.curveKey ? parts.curveKey->key() : std::nullopt;
        const boost::shared_ptr<scene::item::Item> item = chosen ? scene.item(chosen->item) : boost::shared_ptr<scene::item::Item>();
        if (!chosen || !item) {
            return v3d::type::fail("interpolation: no key is chosen in the graph editor, and none was named");
        }
        std::ignore = arguments->names("items", [&item]() { return std::vector<std::string>{ item->name() }; });
        std::ignore = arguments->text("path", [&chosen]() { return chosen->path; });
        std::ignore = arguments->number("frame", [&chosen]() { return script::decimal(chosen->frame); });
        return std::vector<scene::CurveKey>{ *chosen };
    }
    // a path left out stays out, so its line names every curve again
    const bool given = arguments->has("path");
    const std::string path = given ? arguments->text("path", []() { return std::string(); }) : std::string();
    if (given && path.empty()) {
        return v3d::type::fail("interpolation: a path names a property, such as translation.x");
    }
    return items(scene, arguments, "items", "interpolation").transform([&](const scene::Items& items) {
        const float frame = static_cast<float>(arguments->number("frame", [&scene]() { return static_cast<double>(scene.timeline().frame); }));
        std::vector<scene::CurveKey> keys;
        for (const boost::shared_ptr<scene::item::Item>& item : items) {
            keys.push_back({ .item = item->id(), .path = path, .frame = frame });
        }
        return keys;
    });
}

/**
 * The values a placement command's arguments give, and the space they are in, which is the
 * parent's unless "space" names the scene's. A value not given is not filled.
 * @return the values, or why the space is not one, which it has not reported
 **/
std::expected<command::Placing, v3d::type::Failure> placing(script::Arguments* arguments) {
    command::Placing values;
    for (const auto& [name, value] : { std::pair{ "translation", &values.translation }, std::pair{ "rotation", &values.rotation },
        std::pair{ "scale", &values.scale } }) {
        if (arguments->has(name)) {
            *value = arguments->vector(name, {});
        }
    }
    const std::string space = arguments->text("space", []() { return std::string("parent"); });
    if (space == "scene") {
        values.space = command::Placing::Space::Scene;
    } else if (space != "parent") {
        return v3d::type::fail("place: " + space + " is not a space, which is parent or scene");
    }
    return values;
}

/**
 * The document ids of the joints some slots stand on.
 **/
std::set<std::int64_t> jointsOf(const Slots& slots) {
    std::set<std::int64_t> joints;
    for (const scene::item::flat::SlotSet& each : slots) {
        for (const scene::item::flat::Slot& slot : each.figure->setup().slots) {
            if (each.slots.contains(slot.id)) {
                joints.insert(slot.joint);
            }
        }
    }
    return joints;
}

/**
 * The items and the slots a command copies or deletes: those its "items" and "slots" name. With
 * neither given, they are the chosen slots, and the selected items but the joints of those slots,
 * which then fill the parameters.
 **/
std::expected<Taken, v3d::type::Failure> taken(const EditCommands::Parts& parts, script::Arguments* arguments, const std::string& what) {
    const scene::Scene& scene = *parts.document->scene();
    Slots chosen;
    if (!arguments->has("items") && !arguments->has("slots")) {
        chosen = rig::chosenSlots(scene, *parts.tools.slots);
        const std::set<std::int64_t> joints = jointsOf(chosen);
        scene::Items others;
        for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
            if (!joints.contains(item->documentId())) {
                others.push_back(item);
            }
        }
        if (!chosen.empty()) {
            std::ignore = arguments->names("slots", [&chosen]() { return rig::slotTexts(chosen); });
        }
        if (!others.empty()) {
            std::ignore = arguments->names("items", [&others]() { return script::names(others); });
        }
    }
    const bool slotsAlone = arguments->has("slots") && !arguments->has("items");
    const std::expected<scene::Items, v3d::type::Failure> named = slotsAlone ? scene::Items() : items(scene, arguments, "items", what);
    if (!named) {
        return std::unexpected(named.error());
    }
    if (chosen.empty() && arguments->has("slots")) {
        return rig::slotsNamed(scene, rig::textsOf(arguments, "slots"), what).transform([&named](const Slots& slots) { return Taken(*named, slots); });
    }
    return Taken(*named, chosen);
}

/**
 * The id of every slot of the figures of some slots.
 **/
std::set<std::int64_t> besides(const Slots& slots) {
    std::set<std::int64_t> ids;
    for (const scene::item::flat::SlotSet& each : slots) {
        for (const scene::item::flat::Slot& slot : each.figure->setup().slots) {
            ids.insert(slot.id);
        }
    }
    return ids;
}

/**
 * Choose the copies of some slots in their place. A copy stands on the joint its slot does, so the
 * slots of a copied joint are not among them.
 * @param before the slots the figures had before the copies
 **/
void chooseCopies(const EditCommands::Parts& parts, const Slots& copied, const std::set<std::int64_t>& before) {
    if (copied.empty()) {
        return;
    }
    const std::set<std::int64_t> joints = jointsOf(copied);
    parts.tools.slots->clear();
    for (const scene::item::flat::SlotSet& each : copied) {
        for (const scene::item::flat::Slot& slot : each.figure->setup().slots) {
            if (!before.contains(slot.id) && joints.contains(slot.joint)) {
                parts.tools.slots->click(parts.document->scene().get(), { .slot = slot.id }, true);
            }
        }
    }
}

};  // namespace

/**
 **/
EditCommands::EditCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void EditCommands::registerCommands(CommandTable* table) const {
    registerCreate(table);
    registerModelling(table);
    registerAttributes(table);
    registerInterpolation(table);
    registerValues(table);
    const Parts parts = parts_;
    table->script("timeline::set", { { "items", script::Type::Items }, { "frame", script::Type::Integer } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "set key").and_then([parts, arguments](const scene::Items& items) {
            const int frame = arguments->integer("frame", [parts]() { return parts.document->scene()->timeline().frame; });
            return parts.document->key(items, frame);
        }));
    });
    // the keys deleted are those a script names, or the chosen keys, which then fill the
    // parameter. They stop being chosen once they are deleted
    table->script("timeline::delete_keys", { { "keys", script::Type::Keys } }, [parts](script::Arguments* arguments) -> Ran {
        const std::expected<std::vector<scene::FrameKey>, v3d::type::Failure> named = keys(*parts.document->scene(), arguments,
            [&parts]() { return parts.keys->all(); }, "delete keys");
        if (!named) {
            return parts.reporter.refuse(named.error().reason);
        }
        const document::Outcome outcome = parts.document->deleteKeys(*named);
        if (outcome) {
            parts.keys->drop(*named);
        }
        return parts.reporter.report(outcome);
    });
    table->script("timeline::auto_key", { { "on", script::Type::Boolean } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(parts.document->autoKey(arguments->boolean("on", [parts]() { return !parts.document->scene()->timeline().autoKey; })));
    });
    table->check("timeline::auto_key", [parts]() { return parts.document->scene()->timeline().autoKey; });
    table->script("edit::hide", { { "items", script::Type::Items } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "hide").and_then([parts](const scene::Items& items) {
            return parts.document->hide(items);
        }));
    });
    table->script("edit::show_all", [parts]() { return parts.reporter.report(parts.document->showAll()); });
    table->script("edit::isolate", { { "items", script::Type::Items } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "isolate").and_then([parts](const scene::Items& items) {
            return parts.document->isolate(items);
        }));
    });
    table->script("edit::duplicate", { { "items", script::Type::Items }, { "slots", script::Type::Texts } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(taken(parts, arguments, "duplicate").and_then([&parts](const Taken& taken) {
            const std::set<std::int64_t> before = besides(taken.second);
            return parts.document->duplicate(taken.first, taken.second).transform([&](const document::Done& done) {
                chooseCopies(parts, taken.second, before);
                return done;
            });
        }));
    });
    // a script cannot call a function named delete
    table->script("edit::remove", { { "items", script::Type::Items }, { "slots", script::Type::Texts } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(taken(parts, arguments, "delete").and_then([&parts](const Taken& taken) {
            return parts.document->remove(taken.first, taken.second);
        }));
    });
    table->script("edit::make_unique", { { "items", script::Type::Items } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "make unique").and_then([parts](const scene::Items& items) {
            return parts.document->makeUnique(items);
        }));
    });
    // the order is named by its axes from the one turned first, and there is none to fill when no
    // script gives one
    table->script("edit::rotation_order", { { "items", script::Type::Items }, { "order", script::Type::Text }, { "keep_pose", script::Type::Boolean } },
        [parts](script::Arguments* arguments) -> Ran {
            return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "rotation order").and_then([parts, arguments](const scene::Items& items) {
                return order(arguments).and_then([parts, arguments, &items](scene::item::Item::Order order) {
                    const bool pose = arguments->boolean("keep_pose", []() { return false; });
                    return parts.document->reorder(items, order, pose ? command::Reorder::Keep::Pose : command::Reorder::Keep::Angles);
                });
            }));
        });
    // a value left out keeps what each item shows, so it is not filled. The rotation is in each
    // item's own order
    table->script("transform::place", { { "items", script::Type::Items }, { "translation", script::Type::Vector }, { "rotation", script::Type::Vector },
        { "scale", script::Type::Vector }, { "space", script::Type::Text } }, [parts](script::Arguments* arguments) -> Ran {
            return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "place").and_then([parts, arguments](const scene::Items& items) {
                return placing(arguments).and_then([parts, &items](const command::Placing& values) { return parts.document->place(items, values); });
            }));
        });
    table->script("edit::undo", [parts]() { return parts.reporter.report(parts.document->undo()); });
    table->script("edit::redo", [parts]() { return parts.reporter.report(parts.document->redo()); });
}

/**
 **/
void EditCommands::restore() const {
    if (!parts_.settings) {
        return;
    }
    const std::optional<std::string> kept = parts_.settings->text(NEW_KEYS);
    const std::optional<v3d::animation::Curve::Interpolation> found = kept ? command::interpolationNamed(*kept) : std::nullopt;
    if (found) {
        parts_.document->scene()->keying(*found);
    }
}

/**
 **/
void EditCommands::registerInterpolation(CommandTable* table) const {
    const Parts parts = parts_;
    // there is no interpolation to fill when no script gives one
    table->script("timeline::interpolation", { { "interpolation", script::Type::Text }, { "items", script::Type::Items },
        { "path", script::Type::Text }, { "frame", script::Type::Number } }, [parts](script::Arguments* arguments) -> Ran {
            return parts.reporter.report(interpolation(arguments, "interpolation").and_then([&parts, arguments](v3d::animation::Curve::Interpolation how) {
                return curveKeys(parts, arguments).and_then([&parts, how](const std::vector<scene::CurveKey>& keys) {
                    return parts.document->interpolate(keys, how);
                });
            }));
        });
    // the setting is the user's, so it is kept in their settings and the history does not hold it
    table->script("timeline::new_key_interpolation", { { "interpolation", script::Type::Text } }, [parts](script::Arguments* arguments) -> Ran {
        const std::expected<v3d::animation::Curve::Interpolation, v3d::type::Failure> how = interpolation(arguments, "new key interpolation");
        if (!how) {
            return parts.reporter.refuse(how.error().reason);
        }
        parts.document->scene()->keying(*how);
        // a setting that cannot be saved still holds until the editor closes, so a script goes on
        const std::string named(command::name(*how));
        std::string kept;
        if (parts.settings) {
            parts.settings->set(NEW_KEYS, named);
            if (const std::expected<void, v3d::type::Failure> saved = parts.settings->save(); !saved) {
                kept = ", until the editor closes: " + saved.error().describe();
            }
        }
        return parts.reporter.report(document::Done{ .message = "new keys are " + named + kept });
    });
}

/**
 **/
void EditCommands::registerValues(CommandTable* table) const {
    const Parts parts = parts_;
    // a value left out is the timeline's, which fills it. With none given there is nothing to set
    table->script("timeline::range", { { "start", script::Type::Integer }, { "end", script::Type::Integer }, { "rate", script::Type::Number } },
        [parts](script::Arguments* arguments) -> Ran {
            if (!arguments->has("start") && !arguments->has("end") && !arguments->has("rate")) {
                return parts.reporter.refuse("range: give a start, an end or a rate");
            }
            const scene::Timeline timeline = parts.document->scene()->timeline();
            const int start = arguments->integer("start", [&timeline]() { return timeline.start; });
            const int end = arguments->integer("end", [&timeline]() { return timeline.end; });
            const float rate = static_cast<float>(arguments->number("rate", [&timeline]() { return script::decimal(timeline.rate); }));
            return parts.reporter.report(parts.document->timing(rate, start, end));
        });
    // the item renamed is the one a script names, or the one selected item, which then fills
    // the parameter. There is no name to fill when no script gives one
    table->script("edit::rename", { { "item", script::Type::Item }, { "name", script::Type::Text } }, [parts](script::Arguments* arguments) -> Ran {
        const scene::Scene& scene = *parts.document->scene();
        if (!arguments->has("item") && scene.selection().size() != 1) {
            return parts.reporter.refuse("rename: one item is renamed, so name it or select it alone");
        }
        const std::string named = arguments->text("item", [&scene]() { return scene.selection().front()->name(); });
        const boost::shared_ptr<scene::item::Item> item = scene.named(named);
        if (!item) {
            return parts.reporter.refuse("rename: there is no item called " + named);
        }
        if (!arguments->has("name")) {
            return parts.reporter.refuse("rename: a name is given");
        }
        return parts.reporter.report(parts.document->rename(item, arguments->text("name", []() { return std::string(); })));
    });
    // there is no path or value to fill when no script gives one
    table->script("edit::set", { { "items", script::Type::Items }, { "path", script::Type::Text }, { "value", script::Type::Number } },
        [parts](script::Arguments* arguments) -> Ran {
            if (!arguments->has("path") || !arguments->has("value")) {
                return parts.reporter.refuse("set: a path, such as lens.fov, and a value are given");
            }
            return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "set").and_then([parts, arguments](const scene::Items& items) {
                const std::string path = arguments->text("path", []() { return std::string(); });
                const float value = static_cast<float>(arguments->number("value", []() { return 0.0; }));
                return parts.document->set(items, path, value);
            }));
        });
}

/**
 **/
void EditCommands::registerCreate(CommandTable* table) const {
    const Parts parts = parts_;
    for (const auto& [name, primitive] : std::vector<std::pair<const char*, document::Document::Primitive>>{
        { "cube", document::Document::Primitive::Cube }, { "plane", document::Document::Primitive::Plane },
        { "cylinder", document::Document::Primitive::Cylinder }, { "cone", document::Document::Primitive::Cone } }) {
        table->script(std::string("create::poly::") + name, [parts, primitive]() {
            return parts.reporter.report(parts.document->createPrimitive(primitive));
        });
    }
    for (const auto& [name, projection] : std::vector<std::pair<const char*, scene::item::Camera::Projection>>{
        { "create::perspective::camera", scene::item::Camera::Projection::Perspective },
        { "create::ortho::camera", scene::item::Camera::Projection::Orthographic } }) {
        table->script(name, viewed(Seen::Lens), [parts, projection](script::Arguments* arguments) {
            return parts.reporter.report(viewpoint(parts.places, arguments, Seen::Lens, "a camera is made").and_then(
                [&parts, projection](const v3d::type::camera::Profile& at) { return parts.document->createCamera(at, projection); }));
        });
    }
    for (const auto& [name, type] : std::vector<std::pair<const char*, scene::item::Light::Type>>{
        { "create::light::point", scene::item::Light::Type::Point }, { "create::light::distant", scene::item::Light::Type::Distant },
        { "create::light::spot", scene::item::Light::Type::Spot } }) {
        table->script(name, viewed(Seen::Placement), [parts, type](script::Arguments* arguments) {
            return parts.reporter.report(viewpoint(parts.places, arguments, Seen::Placement, "a light is made").and_then(
                [&parts, type](const v3d::type::camera::Profile& at) { return parts.document->createLight(at, type); }));
        });
    }
    for (const auto& [name, type] : std::vector<std::pair<const char*, scene::item::CurveType>>{
        { "create::curve::poly", scene::item::CurveType::Poly }, { "create::curve::bezier", scene::item::CurveType::Bezier },
        { "create::curve::catmull_rom", scene::item::CurveType::CatmullRom }, { "create::curve::nurbs", scene::item::CurveType::Nurbs } }) {
        table->script(name, [parts, type]() { return parts.reporter.report(parts.document->createCurve(type)); });
    }
    table->script("create::group", { { "items", script::Type::Items } }, [parts](script::Arguments* arguments) {
        return parts.reporter.report(items(*parts.document->scene(), arguments, "items", "group").and_then([parts](const scene::Items& items) {
            return parts.document->group(items);
        }));
    });
}

/**
 **/
void EditCommands::registerModelling(CommandTable* table) const {
    onParts(table, "transform::poly::split_edge", selection::SelectMask::Edge, "split edge", [](document::Document* document) { return document->splitEdges(); });
    onParts(table, "transform::poly::split_face", selection::SelectMask::Vertex, "split face", [](document::Document* document) { return document->splitFace(); });
    onParts(table, "transform::poly::extrude_face", selection::SelectMask::Face, "extrude face", [](document::Document* document) { return document->extrudeFaces(); });
    onParts(table, "transform::poly::inset_face", selection::SelectMask::Face, "inset face", [](document::Document* document) { return document->insetFaces(); });
    onParts(table, "transform::poly::merge_vertices", selection::SelectMask::Vertex, "merge vertices",
        [](document::Document* document) { return document->mergeVertices(); });

    // an offset has no value to fill when a script gives none, and is refused before the parts
    // are selected
    const Parts parts = parts_;
    const std::vector<selection::SelectMask> moved{ selection::SelectMask::Vertex, selection::SelectMask::Edge, selection::SelectMask::Face,
        selection::SelectMask::Handle };
    table->script("transform::poly::move", { { "parts", script::Type::Parts }, { "offset", script::Type::Vector } },
        [parts, moved](script::Arguments* arguments) -> Ran {
            if (!arguments->has("offset")) {
                return parts.reporter.refuse("move: an offset is given as three numbers in the item's own space");
            }
            const glm::vec3 offset = arguments->vector("offset", []() { return glm::vec3(0.0F); });
            return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, moved, "move",
                [&parts, offset](scene::item::Component kind) { return parts.document->moveParts(kind, offset); });
        });
}

/**
 **/
void EditCommands::onParts(CommandTable* table, const std::string& name, selection::SelectMask mask, const std::string& what,
    const std::function<document::Outcome(document::Document* document)>& run) const {
    const Parts parts = parts_;
    table->script(name, { { "parts", script::Type::Parts } }, [parts, mask, what, run](script::Arguments* arguments) {
        return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, mask, what,
            [&parts, &run]() { return run(parts.document.get()); });
    });
}

/**
 **/
void EditCommands::registerAttributes(CommandTable* table) const {
    const Parts parts = parts_;
    onParts(table, "transform::poly::shade_smooth", selection::SelectMask::Face, "shade smooth", [](document::Document* document) { return document->shade(false); });
    onParts(table, "transform::poly::shade_flat", selection::SelectMask::Face, "shade flat", [](document::Document* document) { return document->shade(true); });
    onParts(table, "transform::poly::mark_sharp", selection::SelectMask::Edge, "mark sharp", [](document::Document* document) { return document->sharpen(true); });
    onParts(table, "transform::poly::clear_sharp", selection::SelectMask::Edge, "clear sharp", [](document::Document* document) { return document->sharpen(false); });

    // a crease and a colour have no value to fill when a script gives none, and are refused
    // before the parts are selected
    const std::vector<selection::SelectMask> creased{ selection::SelectMask::Edge, selection::SelectMask::Vertex };
    table->script("transform::poly::crease", { { "parts", script::Type::Parts }, { "sharpness", script::Type::Number } },
        [parts, creased](script::Arguments* arguments) -> Ran {
            if (!arguments->has("sharpness")) {
                return parts.reporter.refuse("crease: a sharpness from 0 to 10 is given");
            }
            const float sharpness = static_cast<float>(arguments->number("sharpness", []() { return 0.0; }));
            return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, creased, "crease",
                [&parts, sharpness](scene::item::Component kind) { return parts.document->crease(kind, sharpness); });
        });
    table->script("transform::poly::clear_crease", { { "parts", script::Type::Parts } }, [parts, creased](script::Arguments* arguments) {
        return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, creased, "clear crease",
            [&parts](scene::item::Component kind) { return parts.document->crease(kind, 0.0F); });
    });
    const std::vector<selection::SelectMask> painted{ selection::SelectMask::Vertex, selection::SelectMask::Face };
    table->script("transform::poly::color", { { "parts", script::Type::Parts }, { "color", script::Type::Vector } },
        [parts, painted](script::Arguments* arguments) -> Ran {
            if (!arguments->has("color")) {
                return parts.reporter.refuse("color: a color is given as its linear red, green and blue");
            }
            const glm::vec3 colour = arguments->vector("color", []() { return glm::vec3(1.0F); });
            return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, painted, "color",
                [&parts, colour](scene::item::Component kind) { return parts.document->colour(kind, colour); });
        });

    // the rectangle is the whole texture but for the corners a script gives
    table->script("transform::poly::project_uvs", { { "parts", script::Type::Parts }, { "min", script::Type::Pair }, { "max", script::Type::Pair } },
        [parts](script::Arguments* arguments) {
            command::UvRect rect;
            if (const std::vector<float> min = arguments->numbers("min"); min.size() == 2) {
                rect.min = glm::vec2(min[0], min[1]);
            }
            if (const std::vector<float> max = arguments->numbers("max"); max.size() == 2) {
                rect.max = glm::vec2(max[0], max[1]);
            }
            return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, selection::SelectMask::Face, "project uvs",
                [&parts, &rect]() { return parts.document->projectUvs(rect); });
        });
}

};  // namespace v3d::editor::app
