/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Subjects.h"

#include <api/brep/weight/Spread.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app {

/**
 **/
std::expected<scene::Items, v3d::type::Failure> items(const scene::Scene& scene, script::Arguments* arguments,
    std::string_view parameter, const std::string& what) {
    scene::Items found;
    const std::vector<std::string> named = arguments->names(parameter, [&scene]() { return script::names(scene.selection()); });
    if (const std::optional<std::string> problem = script::resolve(scene, named, &found)) {
        return v3d::type::fail(what + ": " + *problem);
    }
    return found;
}

/**
 **/
std::expected<boost::shared_ptr<scene::item::Mesh>, v3d::type::Failure> mesh(const scene::Scene& scene, script::Arguments* arguments,
    const std::string& what, std::string_view changed) {
    const std::vector<boost::shared_ptr<scene::item::Mesh>> selected = scene.selected<scene::item::Mesh>();
    if (!arguments->has("item") && selected.size() != 1) {
        return v3d::type::fail(what + ": " + std::string(changed) + " is one mesh's, so name the item or select it alone");
    }
    const std::string named = arguments->text("item", [&selected]() { return selected.front()->name(); });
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
std::string skin(const scene::item::Mesh& item, script::Arguments* arguments) {
    std::vector<std::string> skins;
    for (const scene::deform::Deformer& each : item.deformers().deformers()) {
        if (each.kind->binds()) {
            skins.push_back(each.name);
        }
    }
    if (!arguments->has("deformer") && skins.size() != 1) {
        return "";
    }
    return arguments->text("deformer", [&skins]() { return skins.front(); });
}

/**
 **/
v3d::brep::weight::Spread spread(script::Arguments* arguments) {
    v3d::brep::weight::Spread made;
    if (arguments->has("resolution")) {
        made.resolution = static_cast<std::uint32_t>(std::max(arguments->integer("resolution", {}), 0));
    }
    if (arguments->has("falloff")) {
        made.falloff = static_cast<float>(arguments->number("falloff", {}));
    }
    return made;
}

/**
 **/
Ran masked(const Reporter& reporter, const Tools& tools, scene::Scene* scene, script::Arguments* arguments,
    selection::SelectMask mask, const std::string& name, const std::function<document::Outcome()>& operation) {
    return masked(reporter, tools, scene, arguments, std::vector<selection::SelectMask>{ mask }, name,
        [&operation](scene::item::Component /*kind*/) { return operation(); });
}

/**
 **/
Ran masked(const Reporter& reporter, const Tools& tools, scene::Scene* scene, script::Arguments* arguments,
    const std::vector<selection::SelectMask>& masks, const std::string& name, const std::function<document::Outcome(scene::item::Component kind)>& operation) {
    const auto selectsParts = [](selection::SelectMask mask) { return selection::componentOf(mask).has_value(); };
    if (masks.empty() || !std::ranges::all_of(masks, selectsParts)) {
        return reporter.refuse(name + " works on no kind of part");
    }
    if (arguments->has("parts")) {
        // the parts are of the kind the first of them names, when one of the masks selects it.
        // The mask changes before the parts are selected, since a change of mask deselects
        // every part. A refusal changes neither.
        const std::vector<std::string> parts = arguments->names("parts", {});
        selection::SelectMask mask = masks.front();
        if (const std::optional<script::Part> first = parts.empty() ? std::nullopt : script::part(parts.front())) {
            const auto found = std::ranges::find_if(masks, [&first](selection::SelectMask each) { return selection::componentOf(each) == first->kind; });
            mask = found == masks.end() ? mask : *found;
        }
        const scene::item::Component kind = *selection::componentOf(mask);
        if (const std::optional<std::string> problem = script::refusal(*scene, parts, kind)) {
            return reporter.refuse(name + ": " + *problem);
        }
        tools.selectMask(mask);
        std::ignore = script::select(scene, parts, kind);
        return reporter.report(operation(kind));
    }
    const selection::SelectMask current = tools.select->mask();
    if (std::ranges::find(masks, current) == masks.end()) {
        std::string named;
        for (std::size_t at = 0; at < masks.size(); at++) {
            if (at > 0) {
                named += at + 1 == masks.size() ? " or " : ", ";
            }
            named += selectMaskName(masks[at]);
        }
        return reporter.refuse(name + " needs the " + named + " select mask");
    }
    arguments->names("parts", [scene]() { return script::selectedParts(*scene, scene->selection()); });
    return reporter.report(operation(*selection::componentOf(current)));
}

/**
 **/
std::expected<std::vector<scene::FrameKey>, v3d::type::Failure> keys(const scene::Scene& scene, script::Arguments* arguments,
    const std::function<std::vector<scene::FrameKey>()>& fill, const std::string& what) {
    std::vector<scene::FrameKey> found;
    const std::vector<std::string> named = arguments->names("keys", [&scene, &fill]() { return script::keyNames(scene, fill()); });
    if (const std::optional<std::string> problem = script::resolveKeys(scene, named, &found)) {
        return v3d::type::fail(what + ": " + *problem);
    }
    return found;
}

/**
 **/
std::vector<script::Parameter> viewed(Seen seen) {
    std::vector<script::Parameter> taken{ { "translation", script::Type::Vector }, { "rotation", script::Type::Vector } };
    if (seen != Seen::Placement) {
        taken.insert(taken.end(), { { "fov", script::Type::Number }, { "extent", script::Type::Number }, { "near", script::Type::Number },
            { "far", script::Type::Number } });
    }
    if (seen == Seen::Projection) {
        taken.push_back({ "orthographic", script::Type::Boolean });
    }
    return taken;
}

/**
 **/
std::expected<v3d::type::camera::Profile, v3d::type::Failure> viewpoint(const Places& places, script::Arguments* arguments,
    Seen seen, const std::string& what) {
    const std::vector<script::Parameter> taken = viewed(seen);
    const boost::shared_ptr<view::ViewPort> view = places.activeView();
    const bool active = view && view->camera();
    const bool given = std::ranges::all_of(taken, [arguments](const script::Parameter& each) { return arguments->has(each.name); });
    if (!active && !given) {
        return v3d::type::fail(what + " at a view, and there is no active view");
    }
    const v3d::type::camera::Profile own = active ? view->camera()->profile() : v3d::type::camera::Profile("view");
    const glm::vec3 translation = arguments->vector("translation", [&own]() { return own.eye(); });
    // the angles are in the order a new item takes, as the camera or light made from them does
    constexpr scene::item::Item::Order order = scene::item::Item::Order::XYZ;
    const glm::vec3 rotation = arguments->vector("rotation", [&own]() { return scene::eulerNear(scene::item::facing(own), glm::vec3(0.0F), order); });
    scene::item::Camera::Lens lens;
    lens.projection = own.orthographic() ? scene::item::Camera::Projection::Orthographic : scene::item::Camera::Projection::Perspective;
    lens.fov = own.fov();
    lens.extent = own.orthoZoom();
    lens.clipping = own.clipping();
    if (seen != Seen::Placement) {
        lens.fov = static_cast<float>(arguments->number("fov", [&own]() { return script::decimal(own.fov()); }));
        lens.extent = static_cast<float>(arguments->number("extent", [&own]() { return script::decimal(own.orthoZoom()); }));
        lens.clipping.x = static_cast<float>(arguments->number("near", [&own]() { return script::decimal(own.clipping().x); }));
        lens.clipping.y = static_cast<float>(arguments->number("far", [&own]() { return script::decimal(own.clipping().y); }));
    }
    if (seen == Seen::Projection) {
        const bool orthographic = arguments->boolean("orthographic", [&own]() { return own.orthographic(); });
        lens.projection = orthographic ? scene::item::Camera::Projection::Orthographic : scene::item::Camera::Projection::Perspective;
    }
    const glm::mat4 world = glm::translate(glm::mat4(1.0F), translation) * glm::mat4_cast(scene::fromEuler(rotation, order));
    return scene::item::profile_of(lens, world, own);
}

};  // namespace v3d::editor::app
