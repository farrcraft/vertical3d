/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "StatusBar.h"

#include "Status.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/ui/paint/Type.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/control/Text.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::chrome {

/**
 **/
std::vector<Status::Button> StatusBar::buttons(const tool::CameraControl& camera, const tool::Transform& transform, const tool::Select& select,
    bool perspective, const tool::WeightBrush* brush, const tool::JointDraw* joints, const tool::MeshEdit* mesh) {
    std::vector<Status::Button> made;
    const auto left = [&made](const std::string& action, const std::string& modifier) {
        made.push_back({ .name = "Left", .action = action, .icon = std::string(LEFT_ICON), .modifier = modifier });
    };
    if (const std::optional<std::string> driven = cameraMove(camera.mode())) {
        left(*driven, std::string());
    } else if (brush != nullptr && brush->on()) {
        const auto subject = brush->subject();
        left(subject ? painting(*brush) : subject.error().reason, std::string());
        left("Dolly", "Alt");
        left("Truck", "Ctrl");
    } else if (joints != nullptr && joints->on()) {
        left(drawing(*joints), std::string());
        left("Dolly", "Alt");
        left("Truck", "Ctrl");
    } else if (mesh != nullptr && mesh->mode() != tool::MeshEdit::Mode::None) {
        left(editing(*mesh), std::string());
        left("Dolly", "Alt");
        left("Truck", "Ctrl");
    } else {
        std::string action = select.adding() ? "Add or remove" : "Select";
        if (const std::optional<std::string> verb = handles(transform.mode())) {
            action += ", or drag a handle to " + *verb;
        }
        left(action, std::string());
        // the keys held with it, while nothing is held
        if (!select.adding()) {
            left("Add or remove", "Shift");
            left("Dolly", "Alt");
            left("Truck", "Ctrl");
        }
    }
    if (perspective) {
        made.push_back({ .name = "Middle", .action = "Orbit", .icon = std::string(MIDDLE_ICON), .modifier = std::string() });
    }
    return made;
}

/**
 **/
std::string StatusBar::selection(const scene::Scene& scene, selection::SelectMask mask) {
    const std::optional<scene::item::Component> kind = componentOf(mask);
    if (!kind) {
        const scene::Items& selected = scene.selection();
        return items(selected) + (selected.size() == 1 ? posing(scene, *selected.front()) : std::string());
    }
    std::size_t number = 0;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        number += parts(scene, *item, *kind);
    }
    if (number == 0) {
        return "Nothing selected";
    }
    switch (*kind) {
        case scene::item::Component::Vertex:
            return document::counted(number, "vertex", "vertices");
        case scene::item::Component::Edge:
            return document::counted(number, "edge", "edges");
        case scene::item::Component::Face:
            return document::counted(number, "face", "faces");
        case scene::item::Component::Handle:
            break;
    }
    return document::counted(number, "handle", "handles");
}

/**
 **/
std::string StatusBar::posing(const scene::Scene& scene, const scene::item::Item& item) {
    std::string made;
    const scene::constraint::List list = scene.constraints();
    for (const scene::constraint::Constraint& each : list.constraints()) {
        const auto there = [&each](const boost::shared_ptr<scene::item::Item>& other) { return other->documentId() == each.target; };
        if (each.on && std::ranges::contains(each.items, item.documentId()) && std::ranges::any_of(scene.items(), there)) {
            made += (made.empty() ? std::string(PART_GAP) + "Posed by " : " and ") + each.name;
        }
    }
    return made;
}

/**
 **/
std::string StatusBar::items(const scene::Items& selected) {
    if (selected.empty()) {
        return "Nothing selected";
    }
    if (selected.size() == 1) {
        const scene::item::Item& item = *selected.front();
        std::string made = Outliner::label(item);
        const auto* mesh = dynamic_cast<const scene::item::Mesh*>(&item);
        if (mesh != nullptr && mesh->geometry()) {
            made += std::string(PART_GAP) + "Vertices " + std::to_string(mesh->geometry()->vertexCount()) + std::string(PART_GAP) + "Faces " +
                std::to_string(mesh->geometry()->faceCount());
        }
        return made;
    }
    // several are counted by kind, in the order kinds are declared
    std::map<scene::item::Item::Kind, std::size_t> kinds;
    for (const boost::shared_ptr<scene::item::Item>& item : selected) {
        kinds[item->kind()]++;
    }
    std::string made;
    for (const auto& [kind, number] : kinds) {
        const std::string one = lower(scene::item::name(kind));
        made += (made.empty() ? "" : std::string(PART_GAP)) + document::counted(number, one, one == "mesh" ? "meshes" : one + "s");
    }
    return made;
}

/**
 **/
std::string StatusBar::frame(const scene::Timeline& timeline) {
    return "Frame " + std::to_string(timeline.frame) + " of " + std::to_string(timeline.end);
}

/**
 **/
Status::Health StatusBar::health(const Timing& timing) {
    if (timing.mean == 0) {
        return Status::Health::Good;
    }
    const double framesPerSecond = SECOND / static_cast<double>(timing.mean);
    const double target = timing.refresh > 0.0 ? timing.refresh : ASSUMED_REFRESH;
    if (framesPerSecond >= target * GOOD_SHARE) {
        return Status::Health::Good;
    }
    return framesPerSecond >= target * POOR_SHARE ? Status::Health::Low : Status::Health::Poor;
}

/**
 **/
std::string StatusBar::rate(std::uint64_t nanoseconds) {
    if (nanoseconds == 0) {
        return {};
    }
    return std::to_string(std::lround(SECOND / static_cast<double>(nanoseconds))) + std::string(RATE_UNIT);
}

/**
 **/
float StatusBar::rateRoom(const v3d::ui::paint::Type& type, const std::string& rate) {
    return std::max(type.width(rate), type.width(std::string(RATE_DIGITS, '0') + std::string(RATE_UNIT)));
}

/**
 **/
std::optional<std::string> StatusBar::cameraMove(tool::CameraControl::CameraMode mode) {
    switch (mode) {
        case tool::CameraControl::CAMERA_MODE_ZOOM:
            return "Zoom";
        case tool::CameraControl::CAMERA_MODE_TRUCK:
            return "Truck";
        case tool::CameraControl::CAMERA_MODE_PAN:
            return "Orbit";
        case tool::CameraControl::CAMERA_MODE_DOLLY:
            return "Dolly";
        case tool::CameraControl::CAMERA_MODE_PITCH:
            return "Pitch";
        case tool::CameraControl::CAMERA_MODE_NONE:
            break;
    }
    return std::nullopt;
}

/**
 **/
std::string StatusBar::drawing(const tool::JointDraw& joints) {
    const boost::shared_ptr<scene::item::Item> above = joints.above();
    return above ? "Draw a joint beneath " + above->name() : "Draw the first joint of a chain";
}

/**
 **/
std::string StatusBar::editing(const tool::MeshEdit& mesh) {
    if (!mesh.open()) {
        return "Select a figure or a joint with a mesh first";
    }
    return mesh.mode() == tool::MeshEdit::Mode::Draw ? "Add a point, or drag from one to draw an edge" : "Remove a point or a fixed edge";
}

/**
 **/
std::string StatusBar::painting(const tool::WeightBrush& brush) {
    const v3d::brep::weight::brush::Brush& held = brush.painting().brush;
    std::string made;
    switch (held.kind) {
        case v3d::brep::weight::brush::Brush::Kind::Add:
            made = "Add weight";
            break;
        case v3d::brep::weight::brush::Brush::Kind::Remove:
            made = "Remove weight";
            break;
        case v3d::brep::weight::brush::Brush::Kind::Replace:
            made = "Replace weight";
            break;
        case v3d::brep::weight::brush::Brush::Kind::Smooth:
            made = "Smooth weight";
            break;
    }
    return made + std::string(PART_GAP) + std::format("Radius {:.3g}", held.radius) + std::string(PART_GAP) + std::format("Strength {:.2g}", held.strength);
}

/**
 **/
std::optional<std::string> StatusBar::handles(tool::Transform::Mode mode) {
    switch (mode) {
        case tool::Transform::Mode::Translate:
            return "move";
        case tool::Transform::Mode::Rotate:
            return "rotate";
        case tool::Transform::Mode::Scale:
            return "scale";
        case tool::Transform::Mode::None:
            break;
    }
    return std::nullopt;
}

/**
 **/
std::size_t StatusBar::parts(const scene::Scene& scene, const scene::item::Item& item, scene::item::Component kind) {
    const std::vector<v3d::brep::Index> chosen = scene.components().of(item.id(), kind);
    const boost::shared_ptr<scene::item::Mesh> mesh = scene.mesh(item.id());
    if (kind != scene::item::Component::Edge || !mesh) {
        return chosen.size();
    }
    const v3d::brep::BRep& geometry = *mesh->geometry();
    std::size_t edges = 0;
    for (const v3d::brep::Index half : chosen) {
        // the half that owns its edge stands for it, and the other only when that one is not chosen
        const v3d::brep::HalfEdge* edge = geometry.edge(half);
        const bool alone = edge == nullptr || edge->pair() == v3d::brep::INVALID_ID ||
            !scene.components().selected(item.id(), scene::item::Component::Edge, edge->pair());
        if (v3d::brep::ownsEdge(geometry, half) || alone) {
            edges++;
        }
    }
    return edges;
}

};  // namespace v3d::editor::control::chrome
