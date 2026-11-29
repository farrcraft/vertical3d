/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SelectMask.h"

#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>

#include <algorithm>
#include <iterator>
#include <optional>
#include <span>
#include <string>

namespace v3d::editor::selection {

namespace {

constexpr NamedMask NAMED[] = {
    { .mask = SelectMask::Object, .name = "object" }, { .mask = SelectMask::Mesh, .name = "mesh" },
    { .mask = SelectMask::Curve, .name = "curve" }, { .mask = SelectMask::Camera, .name = "camera" },
    { .mask = SelectMask::Light, .name = "light" }, { .mask = SelectMask::Vertex, .name = "vertex" },
    { .mask = SelectMask::Edge, .name = "edge" }, { .mask = SelectMask::Face, .name = "face" },
    { .mask = SelectMask::Handle, .name = "handle" },
};

};  // namespace

/**
 **/
std::span<const NamedMask> selectMasks() {
    return NAMED;
}

/**
 **/
bool selectMask(const std::string& name, SelectMask* mask) {
    const NamedMask* found = std::ranges::find_if(NAMED, [&name](const NamedMask& each) { return name == each.name; });
    if (found == std::end(NAMED)) {
        return false;
    }
    if (mask != nullptr) {
        *mask = found->mask;
    }
    return true;
}

/**
 **/
const char* selectMaskName(SelectMask mask) {
    for (const NamedMask& each : NAMED) {
        if (each.mask == mask) {
            return each.name;
        }
    }
    return "object";
}

/**
 **/
bool selectsItems(SelectMask mask) {
    switch (mask) {
    case SelectMask::Object:
    case SelectMask::Mesh:
    case SelectMask::Light:
    case SelectMask::Camera:
    case SelectMask::Curve:
        return true;
    case SelectMask::Vertex:
    case SelectMask::Edge:
    case SelectMask::Face:
    case SelectMask::Handle:
        break;
    }
    return false;
}

/**
 **/
bool takes(SelectMask mask, scene::item::Item::Kind kind) {
    switch (mask) {
    case SelectMask::Object:
        return true;
    case SelectMask::Mesh:
        return kind == scene::item::Item::Kind::Mesh;
    case SelectMask::Light:
        return kind == scene::item::Item::Kind::Light;
    case SelectMask::Camera:
        return kind == scene::item::Item::Kind::Camera;
    case SelectMask::Curve:
        return kind == scene::item::Item::Kind::Curve;
    case SelectMask::Vertex:
    case SelectMask::Edge:
    case SelectMask::Face:
    case SelectMask::Handle:
        break;
    }
    return false;
}

/**
 **/
std::optional<scene::item::Component> componentOf(SelectMask mask) {
    switch (mask) {
        case SelectMask::Vertex:
            return scene::item::Component::Vertex;
        case SelectMask::Edge:
            return scene::item::Component::Edge;
        case SelectMask::Face:
            return scene::item::Component::Face;
        case SelectMask::Handle:
            return scene::item::Component::Handle;
        case SelectMask::Object:
        case SelectMask::Mesh:
        case SelectMask::Camera:
        case SelectMask::Light:
        case SelectMask::Curve:
            break;
    }
    return std::nullopt;
}

};  // namespace v3d::editor::selection
