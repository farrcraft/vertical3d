/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skin.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>

#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Motion.h"
#include "Reference.h"
#include "Skinning.h"
#include "Split.h"

#include <glm/ext/quaternion_double.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::deform {

namespace {

using v3d::brep::weight::Influence;
using v3d::brep::weight::Influences;

/**
 * What takes a point from where it was bound to where a group's joint puts it, by the group's place
 * in the geometry. It is nothing for a group that moves no point.
 **/
using Matrices = std::vector<std::optional<glm::dmat4>>;

/**
 * @return whether every number of a matrix is finite
 **/
bool finite(const glm::dmat4& matrix) {
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            if (!std::isfinite(matrix[column][row])) {
                return false;
            }
        }
    }
    return true;
}

/**
 * The matrix of each group, in the mesh item's own space.
 **/
Matrices matricesOf(const Kind::Given& given) {
    const std::vector<Skinning::Bind>& binds = given.deformer.skinning.binds;
    Matrices made(given.geometry.groups().size());
    const glm::mat4* const mesh = given.found.front().world;
    if (mesh == nullptr) {
        return made;
    }
    const glm::dmat4 fromWorld = glm::inverse(glm::dmat4(*mesh));
    for (std::size_t each = 0; each < binds.size(); each++) {
        const glm::mat4* const joint = given.found[each + 1].world;
        const std::optional<v3d::brep::Index> group = v3d::brep::weight::groupNamed(given.geometry, binds[each].group);
        if (joint == nullptr || !group) {
            continue;
        }
        const glm::dmat4 matrix = fromWorld * glm::dmat4(*joint) * glm::dmat4(binds[each].matrix);
        if (finite(matrix)) {
            made[*group] = matrix;
        }
    }
    return made;
}

/**
 * Average the points each joint gives.
 **/
glm::dvec3 linear(const Influences& influences, const Matrices& matrices, double total, const glm::dvec3& point) {
    glm::dvec3 sum(0.0);
    for (const Influence& influence : influences) {
        if (const std::optional<glm::dmat4>& matrix = matrices[influence.group]) {
            sum += glm::dvec3(*matrix * glm::dvec4(point, 1.0)) * (static_cast<double>(influence.weight) / total);
        }
    }
    return sum;
}

/**
 * Average the joints' motions as dual quaternions.
 *
 * A turn has two quaternions of opposite sign. Each is taken with the sign nearer to that of the
 * joint with the most weight, so the blend goes the short way round.
 **/
glm::dvec3 dual(const Influences& influences, const std::vector<std::optional<Motion>>& motions, double total, const glm::dvec3& point) {
    const Motion* most = nullptr;
    float largest = 0.0F;
    for (const Influence& influence : influences) {
        if (motions[influence.group] && influence.weight > largest) {
            largest = influence.weight;
            most = &*motions[influence.group];
        }
    }
    if (most == nullptr) {
        return point;
    }
    glm::dvec3 stretched(0.0);
    glm::dquat real(0.0, 0.0, 0.0, 0.0);
    glm::dquat moved(0.0, 0.0, 0.0, 0.0);
    for (const Influence& influence : influences) {
        const std::optional<Motion>& motion = motions[influence.group];
        if (!motion) {
            continue;
        }
        const double share = static_cast<double>(influence.weight) / total;
        const double side = glm::dot(motion->real, most->real) < 0.0 ? -share : share;
        stretched += motion->stretch * point * share;
        real = real + (motion->real * side);
        moved = moved + (motion->dual * side);
    }
    const double length = glm::length(real);
    real = real / length;
    moved = moved / length;
    const glm::dquat move = moved * glm::conjugate(real) * 2.0;
    return (real * stretched) + glm::dvec3(move.x, move.y, move.z);
}

/**
 * The motion of each group, in a space the mesh is stretched into.
 **/
std::vector<std::optional<Motion>> motionsOf(const Matrices& matrices, const glm::dmat3& into, const glm::dmat3& back) {
    std::vector<std::optional<Motion>> made(matrices.size());
    for (std::size_t group = 0; group < matrices.size(); group++) {
        if (!matrices[group]) {
            continue;
        }
        const Split parts = split(into * glm::dmat3(*matrices[group]) * back);
        const glm::dvec3 move = into * glm::dvec3((*matrices[group])[3]);
        const glm::dquat turn = glm::normalize(glm::quat_cast(parts.turn));
        made[group] = Motion{ .real = turn, .dual = glm::dquat(0.0, move.x, move.y, move.z) * turn * 0.5, .stretch = parts.stretch };
    }
    return made;
}

};  // namespace

/**
 **/
const std::string& Skin::name() const noexcept {
    return name_;
}

/**
 **/
const std::vector<Kind::Setting>& Skin::settings() const noexcept {
    return settings_;
}

/**
 **/
std::vector<Reference> Skin::references(const Deformer& deformer) const {
    std::vector<Reference> made;
    if (deformer.skinning.binds.empty()) {
        return made;
    }
    made.reserve(deformer.skinning.binds.size() + 1);
    made.push_back({});
    for (const Skinning::Bind& bind : deformer.skinning.binds) {
        made.push_back({ .item = bind.joint });
    }
    return made;
}

/**
 **/
void Skin::apply(const Given& given, std::span<glm::vec3> points) const {
    const std::vector<Influences>* const lists = given.geometry.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    const Skinning& skinning = given.deformer.skinning;
    if (lists == nullptr || skinning.binds.empty()) {
        return;
    }
    const Matrices matrices = matricesOf(given);

    const bool linearly = skinning.method == Skinning::Method::Linear;
    glm::dmat3 into(1.0);
    glm::dmat3 back(1.0);
    std::vector<std::optional<Motion>> motions;
    if (!linearly) {
        const glm::dmat3 size = split(glm::dmat3(skinning.binds.front().matrix)).stretch;
        const glm::dmat3 undone = glm::inverse(size);
        // a mesh bound while it was squashed flat has no size to undo
        if (finite(glm::dmat4(undone))) {
            into = size;
            back = undone;
        }
        motions = motionsOf(matrices, into, back);
    }

    for (std::size_t each = 0; each < points.size(); each++) {
        const Influences& influences = (*lists)[each];
        double total = 0.0;
        for (const Influence& influence : influences) {
            total += matrices[influence.group] ? static_cast<double>(influence.weight) : 0.0;
        }
        if (total > 0.0) {
            const glm::dvec3 point(points[each]);
            points[each] = glm::vec3(linearly ? linear(influences, matrices, total, point) :
                back * dual(influences, motions, total, into * point));
        }
    }
}

};  // namespace v3d::editor::scene::deform
