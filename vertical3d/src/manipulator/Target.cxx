/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Target.h"

#include "FigurePart.h"
#include "FlatJoint.h"
#include "LatticePart.h"
#include "Motion.h"

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/CurveHandle.h>
#include <vertical3d/src/scene/item/CurveParts.h>
#include <vertical3d/src/scene/item/CurvePoint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

namespace {

/**
 * A rotation as it is seen in a mirror across the plane z = 0. Done twice it gives the rotation
 * back.
 **/
glm::quat reflected(const glm::quat& rotation) {
    return glm::quat(rotation.w, -rotation.x, -rotation.y, rotation.z);
}

};  // namespace

/**
 **/
bool Target::startOf(const v3d::brep::BRep& mesh, v3d::brep::Index edge, v3d::brep::Index* vertex) {
    const std::size_t count = mesh.edgeCount();
    for (v3d::brep::Index id = 0; id < count; id++) {
        if (mesh.edge(id)->next() == edge) {
            *vertex = mesh.edge(id)->vertex();
            return true;
        }
    }
    return false;
}

/**
 **/
std::vector<v3d::brep::Index> Target::selectedVertices(const scene::item::Mesh& item, selection::SelectMask kind, const scene::item::Components& components) {
    const v3d::brep::BRep& mesh = *item.geometry();
    std::vector<v3d::brep::Index> vertices;
    if (kind == selection::SelectMask::Vertex) {
        for (const v3d::brep::Index id : components.of(item.id(), scene::item::Component::Vertex)) {
            if (id < mesh.vertexCount()) {
                vertices.push_back(id);
            }
        }
    } else if (kind == selection::SelectMask::Edge) {
        for (const v3d::brep::Index id : components.of(item.id(), scene::item::Component::Edge)) {
            if (id >= mesh.edgeCount()) {
                continue;
            }
            vertices.push_back(mesh.edge(id)->vertex());
            v3d::brep::Index start = 0;
            if (startOf(mesh, id, &start)) {
                vertices.push_back(start);
            }
        }
    } else if (kind == selection::SelectMask::Face) {
        for (const v3d::brep::Index id : components.of(item.id(), scene::item::Component::Face)) {
            if (id >= mesh.faceCount()) {
                continue;
            }
            for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, id)) {
                vertices.push_back(mesh.edge(edge)->vertex());
            }
        }
    }
    std::sort(vertices.begin(), vertices.end());
    vertices.erase(std::unique(vertices.begin(), vertices.end()), vertices.end());
    return vertices;
}

/**
 **/
std::vector<v3d::brep::Index> Target::facesAround(const v3d::brep::BRep& mesh, const std::vector<v3d::brep::Index>& vertices) {
    std::vector<v3d::brep::Index> faces;
    for (const v3d::brep::Index vertex : vertices) {
        const std::vector<v3d::brep::Index> around = v3d::brep::facesAround(mesh, vertex);
        faces.insert(faces.end(), around.begin(), around.end());
    }
    std::sort(faces.begin(), faces.end());
    faces.erase(std::unique(faces.begin(), faces.end()), faces.end());
    return faces;
}

/**
 **/
std::vector<v3d::brep::Index> Target::selectedPoints(const scene::item::Curve& item, const scene::item::Components& components) {
    std::vector<v3d::brep::Index> points;
    for (const v3d::brep::Index point : components.of(item.id(), scene::item::Component::Vertex)) {
        if (scene::item::pointAt(*item.geometry(), point)) {
            points.push_back(point);
        }
    }
    return points;
}

/**
 **/
std::vector<v3d::brep::Index> Target::selectedHandles(const scene::item::Curve& item, const scene::item::Components& components) {
    std::vector<v3d::brep::Index> handles;
    for (const v3d::brep::Index handle : components.of(item.id(), scene::item::Component::Handle)) {
        if (scene::item::handleAt(*item.geometry(), handle)) {
            handles.push_back(handle);
        }
    }
    return handles;
}

/**
 **/
Target::Target() :
    components_(false) {
}

/**
 **/
Target Target::objects(const scene::Items& items, const scene::evaluation::Evaluation& evaluation) {
    Target target;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        if (!item) {
            continue;
        }
        target.items_.push_back(item);
        const scene::Pose pose = evaluation.pose(*item);
        Whole whole{ .parent = evaluation.placed(item->id()).parent, .placement = pose.placement, .rest = pose.rest.value_or(v3d::type::Transform()),
            .solved = evaluation.placed(item->id()).solved };
        if (const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item)) {
            whole.flat.emplace(joint, evaluation);
        }
        target.wholes_.push_back(std::move(whole));
    }
    return target;
}

/**
 **/
Target Target::components(const scene::Items& items, selection::SelectMask kind, const scene::item::Components& components,
    const scene::evaluation::Evaluation& evaluation) {
    Target target;
    target.components_ = true;
    scene::Items curves;
    std::vector<boost::shared_ptr<scene::item::lattice::Lattice>> lattices;
    // the vertices already taken from each geometry, which another mesh on it must not move again
    std::map<const v3d::brep::BRep*, std::vector<v3d::brep::Index>> taken;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const boost::shared_ptr<scene::item::Mesh> mesh = as<scene::item::Mesh>(item);
        if (!mesh) {
            if (as<scene::item::Curve>(item)) {
                curves.push_back(item);
            } else if (const boost::shared_ptr<scene::item::lattice::Lattice> lattice = as<scene::item::lattice::Lattice>(item)) {
                lattices.push_back(lattice);
            }
            continue;
        }
        std::vector<v3d::brep::Index> vertices = selectedVertices(*mesh, kind, components);
        std::vector<v3d::brep::Index>& before = taken[mesh->geometry().get()];
        std::erase_if(vertices, [&before](v3d::brep::Index vertex) { return std::binary_search(before.begin(), before.end(), vertex); });
        before.insert(before.end(), vertices.begin(), vertices.end());
        std::sort(before.begin(), before.end());
        if (vertices.empty()) {
            continue;
        }
        std::vector<v3d::brep::Index> faces = facesAround(*mesh->geometry(), vertices);
        target.items_.push_back(mesh);
        target.parts_.push_back({.mesh = mesh, .vertices = std::move(vertices), .faces = std::move(faces),
            .world = evaluation.placed(mesh->id()).world});
    }

    // only the Vertex and Handle masks name parts of a curve, and only the first one a lattice's
    if (kind != selection::SelectMask::Vertex && kind != selection::SelectMask::Handle) {
        return target;
    }
    for (const boost::shared_ptr<scene::item::Item>& item : curves) {
        const boost::shared_ptr<scene::item::Curve> curve = as<scene::item::Curve>(item);
        CurvePart part{ .curve = curve, .points = {}, .handles = {}, .world = evaluation.placed(curve->id()).world };
        if (kind == selection::SelectMask::Vertex) {
            part.points = selectedPoints(*curve, components);
        } else {
            part.handles = selectedHandles(*curve, components);
        }
        if (part.points.empty() && part.handles.empty()) {
            continue;
        }
        target.items_.push_back(curve);
        target.curves_.push_back(std::move(part));
    }
    for (const boost::shared_ptr<scene::item::lattice::Lattice>& lattice : lattices) {
        LatticePart part = LatticePart::selected(lattice, components, evaluation);
        if (kind == selection::SelectMask::Vertex && !part.points.empty()) {
            target.items_.push_back(lattice);
            target.lattices_.push_back(std::move(part));
        }
    }
    return target;
}

/**
 **/
Target Target::selected(const scene::Scene& scene, selection::SelectMask mask) {
    const scene::evaluation::Evaluation evaluation = scene.evaluate();
    if (selectsItems(mask)) {
        // a mask that takes one kind moves only that kind, though others may be selected
        scene::Items taken;
        for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
            if (takes(mask, item->kind())) {
                taken.push_back(item);
            }
        }
        // an item moved with its parent and again by the motion would move twice
        return objects(scene.uppermost(taken), evaluation);
    }
    Target target = components(scene.selection(), mask, scene.components(), evaluation);
    if (const std::optional<scene::item::Component> kind = componentOf(mask)) {
        target.figures_ = FigurePart::selected(scene, *kind, evaluation);
        for (const FigurePart& part : target.figures_) {
            target.items_.push_back(part.figure);
        }
    }
    return target;
}

/**
 **/
bool Target::empty() const noexcept {
    return items_.empty();
}

/**
 **/
bool Target::components() const noexcept {
    return components_;
}

/**
 **/
const scene::Items& Target::items() const noexcept {
    return items_;
}

/**
 **/
const std::vector<Target::Part>& Target::parts() const noexcept {
    return parts_;
}

/**
 **/
const std::vector<Target::CurvePart>& Target::curves() const noexcept {
    return curves_;
}

/**
 **/
const std::vector<LatticePart>& Target::lattices() const noexcept {
    return lattices_;
}

/**
 **/
const std::vector<FigurePart>& Target::figures() const noexcept {
    return figures_;
}

/**
 **/
bool Target::moved(std::size_t index) const noexcept {
    return index < wholes_.size() && wholes_[index].moved;
}

/**
 **/
float Target::travelled(std::size_t index) const noexcept {
    return index < wholes_.size() ? wholes_[index].travelled : 0.0F;
}

/**
 **/
void Target::imageStays(bool stays) noexcept {
    for (FigurePart& part : figures_) {
        part.imageStays = stays;
    }
}

/**
 **/
glm::vec3 Target::pivot() const {
    glm::vec3 sum(0.0F, 0.0F, 0.0F);
    std::size_t count = 0;
    if (!components_) {
        for (const Whole& whole : wholes_) {
            sum += whole.origin();
            count++;
        }
    } else {
        for (const Part& part : parts_) {
            for (const v3d::brep::Index vertex : part.vertices) {
                sum += glm::vec3(part.world * glm::vec4(part.mesh->geometry()->vertex(vertex)->point(), 1.0F));
                count++;
            }
        }
        for (const CurvePart& part : curves_) {
            const v3d::curve::Curves& geometry = *part.curve->geometry();
            for (const v3d::brep::Index point : part.points) {
                const scene::item::CurvePoint at = *scene::item::pointAt(geometry, point);
                sum += glm::vec3(part.world * glm::vec4(scene::item::controlPoint(geometry.curve(at.curve), at.point), 1.0F));
                count++;
            }
            for (const v3d::brep::Index handle : part.handles) {
                sum += glm::vec3(part.world * glm::vec4(scene::item::handlePosition(geometry, *scene::item::handleAt(geometry, handle)), 1.0F));
                count++;
            }
        }
        const auto add = [&sum, &count](const std::vector<glm::vec3>& positions) {
            for (const glm::vec3& position : positions) {
                sum += position;
                count++;
            }
        };
        for (const LatticePart& part : lattices_) {
            add(part.positions());
        }
        for (const FigurePart& part : figures_) {
            add(part.positions());
        }
    }
    if (count == 0) {
        return sum;
    }
    return sum / static_cast<float>(count);
}

/**
 **/
v3d::type::Transform Target::Whole::own() const {
    return scene::item::posed(rest, placement);
}

/**
 **/
v3d::type::Transform Target::Whole::stands() const {
    return solved ? *solved : own();
}

/**
 **/
bool Target::Whole::mirrored() const {
    return glm::determinant(glm::mat3(parent)) < 0.0F;
}

/**
 **/
glm::quat Target::Whole::axes() const {
    // orientation() keeps a mirrored matrix's x and y and turns its z round, so what is beneath the
    // matrix is seen in a mirror across z
    const glm::quat own = stands().rotation;
    return glm::normalize(scene::evaluation::orientation(parent) * (mirrored() ? reflected(own) : own));
}

/**
 **/
glm::quat Target::Whole::beneath(const glm::quat& turn) const {
    const glm::quat axes = scene::evaluation::orientation(parent);
    const glm::quat carried = glm::inverse(axes) * turn * axes;
    return mirrored() ? reflected(carried) : carried;
}

/**
 **/
glm::vec3 Target::Whole::origin() const {
    return flat ? flat->origin() : glm::vec3(parent * glm::vec4(stands().position, 1.0F));
}

/**
 **/
glm::quat Target::axes() const {
    if (items_.empty()) {
        return glm::quat(1.0F, 0.0F, 0.0F, 0.0F);
    }
    if (components_) {
        if (!parts_.empty()) {
            return scene::evaluation::orientation(parts_.front().world);
        }
        if (!curves_.empty()) {
            return scene::evaluation::orientation(curves_.front().world);
        }
        return scene::evaluation::orientation(lattices_.empty() ? figures_.front().world : lattices_.front().world);
    }
    const Whole& first = wholes_.front();
    return first.flat ? first.flat->axes() : first.axes();
}

/**
 **/
bool Target::flat() const noexcept {
    return !wholes_.empty() && std::ranges::all_of(wholes_, [](const Whole& whole) { return whole.flat.has_value(); });
}

/**
 **/
glm::quat Target::plane() const {
    if (flat()) {
        const Whole& first = wholes_.front();
        if (first.flat) {
            return first.flat->plane();
        }
    }
    return glm::quat(1.0F, 0.0F, 0.0F, 0.0F);
}

/**
 **/
void Target::move(const Motion& motion, const glm::vec3& pivot, const glm::quat& frame) {
    // a distance from the pivot is held above the floor too, or a set or a group of
    // vertices could be turned inside out
    const glm::vec3 spread = glm::max(motion.stretch, glm::vec3(minimum));
    const glm::quat unframe = glm::inverse(frame);
    const auto place = [&](const glm::vec3& point) {
        const glm::vec3 stretched = frame * (spread * (unframe * (point - pivot)));
        return pivot + (motion.turn * stretched) + motion.offset;
    };
    // how far place() moves a point, with nothing lost to rounding by a motion that only offsets
    const auto shift = [&](const glm::vec3& point) {
        const glm::vec3 arm = point - pivot;
        const glm::vec3 stretched = motion.stretch == glm::vec3(1.0F) ? arm : frame * (spread * (unframe * arm));
        return (motion.turn * stretched) - arm + motion.offset;
    };

    if (!components_) {
        // the turn is measured in world space and applies on top of the object's rotation in
        // the world, so it is carried into the parent's axes and multiplied on the left. A
        // scale is in the object's own axes, and goes on the scale the object holds, since a
        // bone's rest may be mirrored. A number the motion does not change is left to the last bit
        for (std::size_t index = 0; index < items_.size(); index++) {
            Whole& whole = wholes_[index];
            if (whole.flat) {
                const glm::vec2 from = whole.flat->translation();
                whole.moved = whole.flat->apply(shift(whole.flat->origin()), motion.turn, motion.stretch, minimum) || whole.moved;
                whole.travelled += glm::distance(whole.flat->translation(), from);
                continue;
            }
            v3d::type::Transform own = whole.placement;
            // a rest only adds to the position, so a move of the object is one of its own numbers
            const glm::vec3 step = cleaned(glm::inverse(glm::mat3(whole.parent)) * shift(whole.origin()));
            own.position += step;
            if (whole.solved) {
                whole.solved->position += step;
            }
            whole.travelled += glm::length(step);
            if (motion.turn != glm::quat(1.0F, 0.0F, 0.0F, 0.0F)) {
                const glm::quat turn = whole.beneath(motion.turn);
                v3d::type::Transform stood = whole.own();
                stood.rotation = glm::normalize(turn * stood.rotation);
                own.rotation = scene::item::fromRest(whole.rest, stood).rotation;
                if (whole.solved) {
                    whole.solved->rotation = glm::normalize(turn * whole.solved->rotation);
                }
            }
            for (int axis = 0; axis < 3; axis++) {
                own.scale[axis] = stretched(own.scale[axis], motion.stretch[axis], minimum);
            }
            whole.placement = own;
            whole.moved = true;
            items_[index]->placement(own);
        }
        return;
    }

    reshape([&place](const glm::mat4& world, const glm::vec3& point) {
        return glm::vec3(glm::inverse(world) * glm::vec4(place(glm::vec3(world * glm::vec4(point, 1.0F))), 1.0F));
    });
}

/**
 **/
void Target::offset(const glm::vec3& offset) {
    if (!components_) {
        return;
    }
    reshape([&offset](const glm::mat4&, const glm::vec3& point) { return point + offset; });
}

/**
 **/
void Target::reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved) {
    for (const Part& part : parts_) {
        v3d::brep::BRep& geometry = *part.mesh->geometry();
        for (const v3d::brep::Index index : part.vertices) {
            v3d::brep::Vertex* vertex = geometry.vertex(index);
            vertex->point(moved(part.world, vertex->point()));
        }
        // a face stores its normal, so every face with a moved corner is brought up to date.
        // A face squashed flat has no normal, and keeps the one it had
        for (const v3d::brep::Index face : part.faces) {
            const glm::vec3 normal = v3d::brep::newellNormal(geometry, face);
            if (normal != glm::vec3(0.0F)) {
                geometry.face(face)->normal(normal);
            }
        }
        // the parts were changed in place, which the mesh does not see for itself
        geometry.touch();
    }

    for (const CurvePart& part : curves_) {
        v3d::curve::Curves& geometry = *part.curve->geometry();
        const auto local = [&part, &moved](const glm::vec3& point) { return moved(part.world, point); };
        // each curve touched is changed as a copy and stored once, and storing it places its
        // automatic handles again
        std::map<std::size_t, v3d::curve::Curve> changed;
        for (const v3d::brep::Index point : part.points) {
            const scene::item::CurvePoint at = *scene::item::pointAt(geometry, point);
            v3d::curve::Curve& curve = changed.try_emplace(at.curve, geometry.curve(at.curve)).first->second;
            scene::item::moveControl(&curve, at.point, local);
        }
        for (const v3d::brep::Index handle : part.handles) {
            const scene::item::CurveHandle at = *scene::item::handleAt(geometry, handle);
            v3d::curve::Curve& curve = changed.try_emplace(at.at.curve, geometry.curve(at.at.curve)).first->second;
            auto& bezier = std::get<v3d::curve::Bezier>(curve.shape);
            const v3d::curve::BezierPoint& held = bezier.points[at.at.point];
            const glm::vec3 position = at.side == v3d::curve::Side::Left ? held.left : held.right;
            v3d::curve::moveHandle(&bezier, at.at.point, at.side, local(position));
        }
        // a curve the move left unusable, such as one with a point gone to infinity, is refused
        // and keeps its shape
        for (auto& [index, curve] : changed) {
            std::ignore = geometry.set(index, std::move(curve));
        }
    }

    for (LatticePart& part : lattices_) {
        part.reshape(moved);
    }
    for (FigurePart& part : figures_) {
        part.reshape(moved);
    }
}

};  // namespace v3d::editor::manipulator
