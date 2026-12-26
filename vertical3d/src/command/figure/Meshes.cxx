/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Meshes.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "Change.h"
#include "Linking.h"
#include "Named.h"
#include "Records.h"
#include "Tracing.h"
#include "Weighing.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;
using Joints = std::vector<boost::shared_ptr<flat::Joint>>;

glm::vec2 moved(const glm::mat3& by, const glm::vec2& point) {
    return { by * glm::vec3(point, 1.0F) };
}

/**
 * From where on its image a point of a region is, with v running up, to where it is on the slot's
 * joint.
 **/
glm::mat3 covering(const flat::Region& region) {
    const float turn = glm::radians(region.rotation);
    const glm::vec2 size = region.size * region.scale;
    const glm::vec2 x = glm::vec2(std::cos(turn), std::sin(turn)) * size.x;
    const glm::vec2 y = glm::vec2(-std::sin(turn), std::cos(turn)) * size.y;
    return { glm::vec3(x, 0.0F), glm::vec3(y, 0.0F), glm::vec3(region.translation - ((x + y) * 0.5F), 1.0F) };
}

/**
 * Work out what a tracing leaves out: a mesh's points and UVs, one for each other, and the corners
 * of its triangles or of one face.
 **/
std::expected<Tracing, v3d::type::Failure> completed(const flat::Region& region, const Tracing& tracing) {
    Tracing made = tracing;
    const glm::mat3 cover = covering(region);
    if (made.points.empty() && made.uvs.empty()) {
        if (!made.triangles.empty()) {
            return v3d::type::fail("points are given with triangles, and there were none");
        }
        made.uvs = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } };
        made.triangles = { 0, 1, 2, 0, 2, 3 };
    }
    if (made.points.empty()) {
        for (const glm::vec2& uv : made.uvs) {
            made.points.push_back(moved(cover, uv));
        }
    } else if (made.uvs.empty()) {
        if (glm::determinant(cover) == 0.0F) {
            return v3d::type::fail("UVs are given with the points for a region that is scaled to nothing");
        }
        const glm::mat3 back = glm::inverse(cover);
        for (const glm::vec2& point : made.points) {
            made.uvs.push_back(moved(back, point));
        }
    }
    if (made.points.size() != made.uvs.size()) {
        return v3d::type::fail("there are " + std::to_string(made.points.size()) + " points and " + std::to_string(made.uvs.size()) + " UVs");
    }
    if (made.triangles.size() % 3 != 0) {
        return v3d::type::fail("a triangle has three points, and " + std::to_string(made.triangles.size()) + " numbers do not make whole triangles");
    }
    if (made.points.size() < 3) {
        return v3d::type::fail("a mesh has at least three points");
    }
    return made;
}

/**
 * Turn the corners of one face to run counter-clockwise.
 **/
void turn(const std::vector<glm::vec2>& points, std::vector<std::uint32_t>* face) {
    float area = 0.0F;
    for (std::size_t corner = 0; corner < face->size(); corner++) {
        const glm::vec2& from = points[(*face)[corner]];
        const glm::vec2& to = points[(*face)[(corner + 1) % face->size()]];
        area += (from.x * to.y) - (to.x * from.y);
    }
    if (area < 0.0F) {
        std::ranges::reverse(*face);
    }
}

/**
 * The geometry of a tracing that is complete. Each point is the vertex of the same number.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> built(const Tracing& tracing) {
    std::vector<std::vector<std::uint32_t>> faces;
    if (tracing.triangles.empty()) {
        std::vector<std::uint32_t>& outline = faces.emplace_back();
        for (std::size_t point = 0; point < tracing.points.size(); point++) {
            outline.push_back(static_cast<std::uint32_t>(point));
        }
    }
    for (std::size_t first = 0; first < tracing.triangles.size(); first += 3) {
        faces.push_back({ tracing.triangles[first], tracing.triangles[first + 1], tracing.triangles[first + 2] });
    }
    brep::build::Polygons polygons;
    for (const glm::vec2& point : tracing.points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    std::set<std::uint32_t> used;
    std::vector<glm::vec2> uvs;
    for (std::vector<std::uint32_t>& face : faces) {
        for (const std::uint32_t point : face) {
            if (point >= tracing.points.size()) {
                return v3d::type::fail("a triangle names point " + std::to_string(point) + ", and the last is " + std::to_string(tracing.points.size() - 1));
            }
        }
        turn(tracing.points, &face);
        polygons.counts.push_back(static_cast<std::uint32_t>(face.size()));
        for (const std::uint32_t point : face) {
            polygons.indices.push_back(point);
            uvs.push_back(tracing.uvs[point]);
            used.insert(point);
        }
    }
    if (used.size() != tracing.points.size()) {
        return v3d::type::fail("each point is in a triangle, and " + std::to_string(tracing.points.size() - used.size()) + " are in none");
    }
    polygons.corners.push_back({ .name = std::string(brep::Attributes::UV), .domain = brep::Domain::Corner, .type = brep::Type::Uv, .values = uvs });
    return brep::build::mesh(polygons, { .winding = brep::build::Winding::CounterClockwise, .weld = false })
        .and_then([](const brep::build::Built& mesh) -> std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> {
            if (mesh.skipped > 0) {
                return v3d::type::fail("a triangle names one point twice");
            }
            return mesh.mesh;
        });
}

/**
 * The mesh an attachment is, or why it cannot be bound.
 **/
std::expected<flat::Mesh*, v3d::type::Failure> meshOf(const flat::Setup& setup, flat::Attachment* attachment) {
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape)) {
        const flat::Attachment& source = *setup.attachment(linked->source);
        return v3d::type::fail(attachment->name + " is linked to " + source.name + " of the slot " + setup.slot(source.slot)->name + ", which is bound instead");
    }
    if (auto* const mesh = std::get_if<flat::Mesh>(&attachment->shape)) {
        return mesh;
    }
    return v3d::type::fail(attachment->name + " is not a mesh");
}

/**
 * The attachment a linked mesh takes its shape from, when it is linked to one of a name.
 **/
std::expected<const flat::Attachment*, v3d::type::Failure> sourceOf(flat::Setup* setup, const Named& named) {
    const auto slot = std::ranges::find(setup->slots, named.slot, &flat::Slot::name);
    const flat::Attachment* const found = slot == setup->slots.end() ? nullptr : scene::attachmentNamed(setup, slot->id, named.region);
    if (found == nullptr) {
        return v3d::type::fail("there is no slot called " + named.slot + " with a region called " + named.region);
    }
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&found->shape)) {
        return setup->attachment(linked->source);
    }
    if (!std::holds_alternative<flat::Mesh>(found->shape)) {
        return v3d::type::fail(found->name + " is not a mesh");
    }
    return found;
}

/**
 * How far a point is from a joint's bone.
 * @param placed from the joint's space to the point's
 **/
float distance(const glm::mat3& placed, float length, const glm::vec2& point) {
    const glm::vec2 from = moved(placed, glm::vec2(0.0F));
    const glm::vec2 along = moved(placed, glm::vec2(length, 0.0F)) - from;
    const float squared = glm::dot(along, along);
    const float at = squared > 0.0F ? glm::clamp(glm::dot(point - from, along) / squared, 0.0F, 1.0F) : 0.0F;
    return glm::distance(point, from + (along * at));
}

/**
 * The joints a mesh is to be bound to, each once, or a failure when one is not the figure's.
 **/
std::expected<Joints, v3d::type::Failure> jointsOf(const Change::Subject& subject, const Joints& given) {
    Joints named;
    for (const boost::shared_ptr<flat::Joint>& joint : given) {
        if (!joint || scene::figureWith(*subject.scene, joint) != subject.figure) {
            return v3d::type::fail((joint ? joint->name() : std::string("what was given")) + " is not a joint of " + subject.figure->name());
        }
        if (std::ranges::find(named, joint) == named.end()) {
            named.push_back(joint);
        }
    }
    return named;
}

/**
 * Give each bind the matrix of the current frame's pose.
 * @param own the document id of the joint of the mesh's slot
 * @param joints one for each bind, in their order
 **/
Checked stand(const scene::Scene& scene, std::int64_t own, const Joints& joints, std::vector<flat::Mesh::Bind>* binds) {
    const glm::mat3 stands = scene::standsAt(scene, own);
    for (std::size_t each = 0; each < joints.size(); each++) {
        const glm::mat3 joint = scene::standsAt(scene, joints[each]->documentId());
        if (glm::determinant(joint) == 0.0F || glm::determinant(stands) == 0.0F) {
            return v3d::type::fail("a mesh cannot be bound where " + joints[each]->name() + " or the joint of its slot is scaled to nothing");
        }
        (*binds)[each].matrix = joints[each]->documentId() == own ? glm::mat3(1.0F) : glm::inverse(joint) * stands;
    }
    return {};
}

/**
 * Bind each joint to its weight group, which is added to the geometry when it is not there.
 *
 * @param held the binds the mesh had, whose groups the joints keep
 * @return the binds, whose matrices are not set yet
 **/
std::expected<std::vector<flat::Mesh::Bind>, v3d::type::Failure> grouped(brep::BRep* geometry, const std::vector<flat::Mesh::Bind>& held, const Joints& joints) {
    std::vector<flat::Mesh::Bind> binds;
    std::unordered_set<std::string> taken;
    for (const flat::Mesh::Bind& bind : held) {
        taken.insert(bind.group);
    }
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        const auto had = std::ranges::find(held, joint->documentId(), &flat::Mesh::Bind::joint);
        const std::string group = had == held.end() ? scene::Scene::unused(joint->rigName(), taken) : had->group;
        taken.insert(group);
        if (!brep::weight::groupNamed(*geometry, group)) {
            if (const auto added = brep::weight::addGroup(*geometry, group); !added) {
                return std::unexpected(added.error());
            }
        }
        binds.push_back({ .group = group, .joint = joint->documentId() });
    }
    return binds;
}

/**
 * Give each point that is in none of the binds' groups to the nearest joint.
 *
 * @param binds each with its matrix
 * @param joints one for each bind, in their order
 * @param stands from the space of the points to the figure's plane, where they are measured
 * @return how many points there were
 **/
std::expected<std::size_t, v3d::type::Failure> assign(brep::BRep* geometry, const std::vector<flat::Mesh::Bind>& binds, const Joints& joints,
    const glm::mat3& stands) {
    std::vector<brep::Index> groups;
    std::vector<glm::mat3> placed;
    for (const flat::Mesh::Bind& bind : binds) {
        groups.push_back(*brep::weight::groupNamed(*geometry, bind.group));
        placed.push_back(stands * glm::inverse(bind.matrix));
    }
    std::vector<std::vector<brep::Index>> given(binds.size());
    const auto* const weights = geometry->attributes().values<brep::weight::Influences>(brep::Attributes::WEIGHTS);
    std::size_t count = 0;
    for (brep::Index id = 0; id < geometry->vertexCount(); id++) {
        const auto bound = [&groups](const brep::weight::Influence& each) { return std::ranges::find(groups, each.group) != groups.end(); };
        if (weights != nullptr && std::ranges::any_of((*weights)[id], bound)) {
            continue;
        }
        const glm::vec2 point = moved(stands, glm::vec2(geometry->vertex(id)->point()));
        std::size_t nearest = 0;
        float least = std::numeric_limits<float>::infinity();
        for (std::size_t each = 0; each < joints.size(); each++) {
            if (const float far = distance(placed[each], joints[each]->length(), point); far < least) {
                nearest = each;
                least = far;
            }
        }
        given[nearest].push_back(id);
        count++;
    }
    for (std::size_t each = 0; each < given.size(); each++) {
        const brep::Assigned done = given[each].empty() ? brep::Assigned(false) : brep::weight::set(*geometry, given[each], groups[each], 1.0F, {})
            .and_then([&](bool /*changed*/) { return brep::weight::normalize(*geometry, given[each], { groups[each] }); });
        if (!done) {
            return std::unexpected(done.error());
        }
    }
    return count;
}

/**
 * The joints a mesh is bound to when none are named: those it has, or all of the figure's.
 **/
Joints defaults(const Change::Subject& subject, const flat::Mesh& mesh) {
    Joints joints = scene::flatJoints(*subject.scene, subject.figure);
    if (!mesh.binds.empty()) {
        std::erase_if(joints, [&mesh](const boost::shared_ptr<flat::Joint>& joint) {
            return std::ranges::find(mesh.binds, joint->documentId(), &flat::Mesh::Bind::joint) == mesh.binds.end();
        });
    }
    return joints;
}

};  // namespace

/**
 **/
Change::Made makeMesh(const Change::Subject& subject, const Tracing& tracing) {
    return Change::ofRegion(subject, {}, "make mesh", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const auto* const region = std::get_if<flat::Region>(&attachment->shape);
        if (region == nullptr) {
            return v3d::type::fail(attachment->name + " is a mesh already");
        }
        return completed(*region, tracing).and_then(built).transform([&](const boost::shared_ptr<brep::BRep>& geometry) {
            attachment->shape = flat::Mesh{ .geometry = geometry, .colour = region->colour, .images = region->images, .shown = region->shown };
            draft->said = "made the region " + subject.region + " a mesh of " + std::to_string(geometry->vertexCount()) + " points";
        });
    });
}

/**
 **/
Change::Made linkMesh(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Linking& linking) {
    const Change::Subject into{ .scene = subject.scene, .figure = subject.figure, .slot = linking.slot };
    return Change::ofSlot(into, project, "link mesh", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        const std::expected<const flat::Attachment*, v3d::type::Failure> source = sourceOf(&draft->setup, { .slot = subject.slot, .region = subject.region });
        if (!source) {
            return std::unexpected(source.error());
        }
        const auto& mesh = std::get<flat::Mesh>((*source)->shape);
        flat::LinkedMesh linked{ .source = (*source)->id, .colour = mesh.colour, .images = mesh.images, .shown = mesh.shown };
        const std::string from = (*source)->name;
        if (!linking.pictures.empty()) {
            Records records(*subject.scene, project->directory());
            const std::expected<std::vector<std::int64_t>, v3d::type::Failure> parts = records.wholes(linking.pictures, &draft->next);
            if (!parts) {
                return std::unexpected(parts.error());
            }
            linked.images = *parts;
            linked.shown = 0;
            draft->images = records.changes();
        }
        const std::string added = draft->add(slot->id, linking.name.empty() ? from : linking.name, linked);
        if (slot->shows.empty()) {
            slot->shows = added;
        }
        draft->said = "linked the mesh " + added + " of the slot " + linking.slot + " to " + from;
        return {};
    });
}

/**
 **/
Change::Made changeSource(const Change::Subject& subject, const Named& source) {
    return Change::ofRegion(subject, {}, "mesh source", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape);
        if (linked == nullptr) {
            return v3d::type::fail(attachment->name + " is not a linked mesh");
        }
        return sourceOf(&draft->setup, source).transform([&](const flat::Attachment* found) {
            linked->source = found->id;
            draft->said = "linked the mesh " + subject.region + " to " + found->name + " of the slot " + draft->setup.slot(found->slot)->name;
        });
    });
}

/**
 **/
Change::Made bindMesh(const Change::Subject& subject, const Joints& joints) {
    return Change::ofRegion(subject, {}, "bind mesh", [&](Change::Draft* draft, const flat::Slot* slot, flat::Attachment* attachment) -> Checked {
        const std::expected<flat::Mesh*, v3d::type::Failure> found = meshOf(draft->setup, attachment);
        if (!found) {
            return std::unexpected(found.error());
        }
        flat::Mesh& mesh = **found;
        const std::expected<Joints, v3d::type::Failure> chosen = jointsOf(subject, joints.empty() ? defaults(subject, mesh) : joints);
        if (!chosen) {
            return std::unexpected(chosen.error());
        }
        const Joints& named = *chosen;
        const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*mesh.geometry);
        std::expected<std::vector<flat::Mesh::Bind>, v3d::type::Failure> binds = grouped(geometry.get(), mesh.binds, named);
        if (!binds) {
            return std::unexpected(binds.error());
        }
        if (const Checked stood = stand(*subject.scene, slot->joint, named, &*binds); !stood) {
            return stood;
        }
        const glm::mat3 stands = scene::standsAt(*subject.scene, slot->joint);
        return assign(geometry.get(), *binds, named, stands).transform([&](std::size_t given) {
            // a mesh that was bound as it is now keeps its geometry
            if (given > 0 || geometry->groups() != mesh.geometry->groups()) {
                mesh.geometry = geometry;
            }
            mesh.binds = std::move(*binds);
            draft->said = "bound the mesh " + subject.region + " to " + std::to_string(named.size()) + (named.size() == 1 ? " joint" : " joints");
        });
    });
}

/**
 **/
Change::Made unbindMesh(const Change::Subject& subject) {
    return Change::ofRegion(subject, {}, "unbind mesh", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) {
        return meshOf(draft->setup, attachment).transform([&](flat::Mesh* mesh) {
            mesh->binds.clear();
            draft->said = "unbound the mesh " + subject.region;
        });
    });
}

/**
 **/
Change::Made weighMesh(const Change::Subject& subject, const Weighing& weighing) {
    return Change::ofRegion(subject, {}, "mesh weights", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const std::expected<flat::Mesh*, v3d::type::Failure> mesh = meshOf(draft->setup, attachment);
        if (!mesh) {
            return std::unexpected(mesh.error());
        }
        const std::string joint = weighing.joint ? weighing.joint->name() : std::string("what was given");
        const auto bind = std::ranges::find((*mesh)->binds, weighing.joint ? weighing.joint->documentId() : 0, &flat::Mesh::Bind::joint);
        if (bind == (*mesh)->binds.end()) {
            return v3d::type::fail(subject.region + " is not bound to " + joint);
        }
        const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*(*mesh)->geometry);
        const brep::Index group = *brep::weight::groupNamed(*geometry, bind->group);
        const auto complete = [&](bool /*changed*/) {
            return brep::weight::normalize(*geometry, weighing.points, { group })
                .and_then([&](bool /*shared*/) { return brep::weight::normalize(*geometry, weighing.points, {}); });
        };
        brep::Assigned done = brep::weight::set(*geometry, weighing.points, group, weighing.weight, {});
        if (weighing.whole) {
            done = done.and_then(complete);
        }
        return done.transform([&](bool /*changed*/) {
            if (geometry->attributes() != (*mesh)->geometry->attributes()) {
                (*mesh)->geometry = geometry;
            }
            draft->said = "gave " + std::to_string(weighing.points.size()) + (weighing.points.size() == 1 ? " point" : " points") + " of " + subject.region +
                " a weight on " + joint;
        });
    });
}

};  // namespace v3d::editor::command::figure
