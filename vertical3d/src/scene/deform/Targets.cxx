/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Targets.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Points.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

namespace {

/**
 * What the name of every target's attribute begins with.
 **/
constexpr std::string_view PREFIX = "target.";

/**
 * The name of the held shape's attribute.
 **/
constexpr std::string_view HELD = "held shape";

/**
 * The name of a target's attribute.
 **/
std::string attributeOf(const std::string& target) {
    return std::string(PREFIX) + target;
}

/**
 * Whether an attribute holds a vector for each point, as a target and a held shape do.
 **/
bool perPoint(const v3d::brep::Layer& layer) {
    return layer.domain == v3d::brep::Domain::Point && layer.type == v3d::brep::Type::Float3;
}

/**
 * The values of an attribute that holds a vector for each point, or null when there is none.
 **/
const PerPoint* valuesOf(const v3d::brep::Attributes& attributes, std::string_view name) {
    const v3d::brep::Layer* const layer = attributes.find(name);
    return layer != nullptr && perPoint(*layer) ? std::get_if<PerPoint>(&layer->values) : nullptr;
}

/**
 * Put values into an attribute that holds a vector for each point, which is added when the mesh
 * does not have it.
 **/
std::expected<void, v3d::type::Failure> put(v3d::brep::BRep* mesh, std::string_view name, const PerPoint& values) {
    return mesh->attributes().add(name, v3d::brep::Domain::Point, v3d::brep::Type::Float3, mesh->vertexCount())
        .transform([&values](v3d::brep::Layer* layer) { layer->values = values; });
}

};  // namespace

/**
 **/
bool reserved(std::string_view name, v3d::brep::Type type) {
    return type == v3d::brep::Type::Float3 && (name.starts_with(PREFIX) || name == HELD);
}

/**
 **/
std::vector<std::string> targetsOf(const v3d::brep::Attributes& attributes) {
    std::vector<std::string> names;
    for (const v3d::brep::Layer& layer : attributes.layers()) {
        if (perPoint(layer) && layer.name.starts_with(PREFIX) && layer.name.size() > PREFIX.size()) {
            names.push_back(layer.name.substr(PREFIX.size()));
        }
    }
    return names;
}

/**
 **/
const PerPoint* targetNamed(const v3d::brep::Attributes& attributes, const std::string& name) {
    return name.empty() ? nullptr : valuesOf(attributes, attributeOf(name));
}

/**
 **/
std::expected<void, v3d::type::Failure> addTarget(v3d::brep::BRep* mesh, const std::string& name, const PerPoint& offsets) {
    if (name.empty()) {
        return v3d::type::fail("a blend shape target has a name");
    }
    if (targetNamed(mesh->attributes(), name) != nullptr) {
        return v3d::type::fail("another blend shape target is called " + name);
    }
    if (offsets.size() != mesh->vertexCount()) {
        return v3d::type::fail("a blend shape target has one offset for each vertex");
    }
    return put(mesh, attributeOf(name), offsets);
}

/**
 **/
bool renameTarget(v3d::brep::Attributes* attributes, const std::string& from, const std::string& to) {
    if (targetNamed(*attributes, from) == nullptr) {
        return false;
    }
    attributes->find(attributeOf(from))->name = attributeOf(to);
    return true;
}

/**
 **/
bool removeTarget(v3d::brep::Attributes* attributes, const std::string& name) {
    return targetNamed(*attributes, name) != nullptr && attributes->remove(attributeOf(name));
}

/**
 **/
const PerPoint* heldShape(const v3d::brep::Attributes& attributes) {
    return valuesOf(attributes, HELD);
}

/**
 **/
std::expected<void, v3d::type::Failure> holdShape(v3d::brep::BRep* mesh) {
    return put(mesh, HELD, pointsOf(*mesh));
}

/**
 **/
bool releaseShape(v3d::brep::Attributes* attributes) {
    return heldShape(*attributes) != nullptr && attributes->remove(HELD);
}

};  // namespace v3d::editor::scene::deform
