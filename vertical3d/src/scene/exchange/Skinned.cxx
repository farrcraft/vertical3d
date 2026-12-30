/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skinned.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/interchange/mesh/Influence.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/deform/wrap/Fitting.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <unordered_set>
#include <vector>

#include "Bending.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/matrix_double3x3.hpp>
#include <glm/ext/matrix_double4x4.hpp>
#include <glm/ext/vector_double3.hpp>
#include <glm/ext/vector_double4.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::scene::exchange {

namespace {

using Bind = deform::Skinning::Bind;

/**
 * The document ids of a scene's items.
 **/
std::unordered_set<std::int64_t> documentsOf(const Scene& scene) {
    std::unordered_set<std::int64_t> made;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        made.insert(each->documentId());
    }
    return made;
}

/**
 * The binds of a skin that move something: those of a joint the scene has and a group the geometry
 * has.
 **/
std::vector<Bind> bindsOf(const std::unordered_set<std::int64_t>& documents, const v3d::brep::BRep& geometry, const deform::Skinning& skinning) {
    std::vector<Bind> made;
    std::ranges::copy_if(skinning.binds, std::back_inserter(made),
        [&](const Bind& bind) { return documents.contains(bind.joint) && v3d::brep::weight::groupNamed(geometry, bind.group); });
    return made;
}

/**
 * The largest sum of a row of a symmetric matrix, which no length grows by more than.
 **/
double growth(const glm::dmat3& stretch) {
    double most = 0.0;
    for (glm::length_t row = 0; row < 3; row++) {
        most = std::max(most, std::abs(stretch[0][row]) + std::abs(stretch[1][row]) + std::abs(stretch[2][row]));
    }
    return most;
}

/**
 * @return whether a stretch leaves every length as it is, but for what floats round away
 **/
bool rigid(const glm::dmat3& stretch) {
    constexpr double CLOSE = 1e-4;
    // a mirrored joint is one that is scaled
    for (glm::length_t column = 0; column < 3; column++) {
        for (glm::length_t row = 0; row < 3; row++) {
            if (std::abs(stretch[column][row] - (column == row ? 1.0 : 0.0)) > CLOSE) {
                return false;
            }
        }
    }
    return true;
}

};  // namespace

/**
 **/
deform::Stack working(const Scene& scene, const item::Mesh& mesh) {
    deform::Stack made = mesh.deformers();
    const std::unordered_set<std::int64_t> documents = documentsOf(scene);
    for (const deform::Deformer& deformer : mesh.deformers().deformers()) {
        const bool loose = deformer.kind->binds() && bindsOf(documents, *mesh.geometry(), deformer.skinning).empty();
        const bool aimless = deformer.kind->blends() && deform::targetNamed(mesh.geometry()->attributes(), deformer.target) == nullptr;
        const bool idle = deformer.kind->refers() && !documents.contains(deformer.item);
        const bool unbound = deformer.kind->wraps() && (!deformer.binding || !deform::wrap::fitting(scene, mesh, deformer));
        if (loose || aimless || idle || unbound) {
            made.enable(deformer.id, false);
        }
    }
    return made;
}

/**
 **/
std::optional<Skinned> skinnedBy(const Scene& scene, const item::Mesh& mesh, const deform::Stack& stack) {
    const std::vector<deform::Deformer>& deformers = stack.deformers();
    const auto last = std::ranges::find_if(deformers.rbegin(), deformers.rend(),
        [](const deform::Deformer& each) { return each.on && !each.kind->blends(); });
    if (last == deformers.rend() || !last->kind->binds()) {
        return std::nullopt;
    }
    const v3d::brep::BRep& geometry = *mesh.geometry();
    Skinned made{ .place = static_cast<std::size_t>(deformers.rend() - last) - 1 };
    for (std::size_t place = made.place + 1; place < deformers.size(); place++) {
        if (deformers[place].on) {
            made.after.push_back(place);
        }
    }
    std::vector<std::optional<std::uint32_t>> jointOf(geometry.groups().size());
    for (const Bind& bind : bindsOf(documentsOf(scene), geometry, last->skinning)) {
        const Skinned::Joint joint{ .item = bind.joint, .matrix = bind.matrix };
        const auto found = std::ranges::find(made.joints, joint);
        jointOf[*v3d::brep::weight::groupNamed(geometry, bind.group)] = static_cast<std::uint32_t>(found - made.joints.begin());
        if (found == made.joints.end()) {
            made.joints.push_back(joint);
        }
    }
    made.influences.resize(geometry.vertexCount());
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    for (std::size_t point = 0; weights != nullptr && point < weights->size(); point++) {
        for (const v3d::brep::weight::Influence& influence : (*weights)[point]) {
            if (const std::optional<std::uint32_t>& joint = jointOf[influence.group]) {
                v3d::interchange::mesh::addInfluence(&made.influences[point], { .joint = *joint, .weight = influence.weight });
            }
        }
    }
    return made;
}

/**
 **/
Skinned::Stretch stretchOf(const Bending& bending, std::size_t place) {
    const std::vector<Bind>& binds = bending.stack().deformers()[place].skinning.binds;
    // the mesh is taken at the size it was bound at, as the skin itself splits a joint's motion
    const glm::dmat3 size = deform::split(glm::dmat3(binds.front().matrix)).stretch;
    const glm::dmat3 undone = glm::inverse(size);
    const bool sized = deform::finite(glm::dmat4(undone));
    double most = 1.0;
    Skinned::Stretch made;
    for (std::size_t frame = 0; frame < bending.frames().size(); frame++) {
        const std::optional<glm::mat4> mesh = bending.world(place, 0, frame);
        for (std::size_t bind = 0; mesh && bind < binds.size(); bind++) {
            const std::optional<glm::mat4> joint = bending.world(place, bind + 1, frame);
            if (!joint) {
                continue;
            }
            const glm::dmat4 motion = glm::inverse(glm::dmat4(*mesh)) * glm::dmat4(*joint) * glm::dmat4(binds[bind].matrix);
            if (!deform::finite(motion)) {
                continue;
            }
            const glm::dmat3 turned(motion);
            most = std::max(most, growth(deform::split(turned).stretch));
            made.scaled = made.scaled || !rigid(deform::split(sized ? size * turned * undone : turned).stretch);
        }
    }
    made.most = static_cast<float>(most);
    return made;
}

/**
 **/
float betweenMethods(Bending* bending, std::size_t place) {
    double most = 0.0;
    for (std::size_t frame = 0; frame < bending->frames().size(); frame++) {
        const deform::Stack& stack = bending->at(frame);
        const deform::Deformer& skin = stack.deformers()[place];
        deform::Skinning other = skin.skinning;
        other.method = other.method == deform::Skinning::Method::Linear ? deform::Skinning::Method::DualQuaternion : deform::Skinning::Method::Linear;
        deform::Stack changed = stack;
        changed.follow(skin.id, other);
        const Bending::Geometry shown = bending->shape(stack, frame);
        const Bending::Geometry written = bending->shape(changed, frame);
        const glm::dmat3 world(bending->world(place, 0, frame).value_or(glm::mat4(1.0F)));
        for (v3d::brep::Index point = 0; point < shown->vertexCount(); point++) {
            most = std::max(most, glm::length(world * glm::dvec3(written->vertex(point)->point() - shown->vertex(point)->point())));
        }
    }
    return static_cast<float>(most);
}

};  // namespace v3d::editor::scene::exchange
