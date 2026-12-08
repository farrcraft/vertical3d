/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "EditCommands.h"

#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace v3d::editor::app {

namespace {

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
    const Parts parts = parts_;
    // each modelling operation takes the parts it works on, under the mask that selects them
    const auto operation = [&parts, table](const std::string& name, selection::SelectMask mask, const std::string& what,
        const std::function<document::Outcome(document::Document* document)>& run) {
        table->script(name, { { "parts", script::Type::Parts } }, [parts, mask, what, run](script::Arguments* arguments) {
            return masked(parts.reporter, parts.tools, parts.document->scene().get(), arguments, mask, what,
                [&parts, &run]() { return run(parts.document.get()); });
        });
    };
    operation("transform::poly::split_edge", selection::SelectMask::Edge, "split edge", [](document::Document* document) { return document->splitEdges(); });
    operation("transform::poly::split_face", selection::SelectMask::Vertex, "split face", [](document::Document* document) { return document->splitFace(); });
    operation("transform::poly::extrude_face", selection::SelectMask::Face, "extrude face", [](document::Document* document) { return document->extrudeFaces(); });
    operation("transform::poly::inset_face", selection::SelectMask::Face, "inset face", [](document::Document* document) { return document->insetFaces(); });
    operation("transform::poly::merge_vertices", selection::SelectMask::Vertex, "merge vertices",
        [](document::Document* document) { return document->mergeVertices(); });
}

};  // namespace v3d::editor::app
