/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Measured.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Polygon.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Places.h"

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace attachment = v3d::animation::rig::attachment;
using v3d::brep::Index;

/**
 * The shares some joints have of one point. They need not sum to one.
 **/
using Shares = std::vector<attachment::Vertices::Influence>;

/**
 * The UVs of each vertex of a geometry, each once, in the order the faces' corners have them.
 **/
std::vector<std::vector<glm::vec2>> uvsOf(const v3d::brep::BRep& mesh) {
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    std::vector<std::vector<glm::vec2>> held(mesh.vertexCount());
    for (Index face = 0; face < mesh.faceCount(); face++) {
        for (const Index corner : v3d::brep::faceLoop(mesh, face)) {
            std::vector<glm::vec2>& known = held[mesh.edge(corner)->vertex()];
            if (std::ranges::find(known, uvs[corner]) == known.end()) {
                known.push_back(uvs[corner]);
            }
        }
    }
    return held;
}

/**
 * Give the engine's mesh the UVs and the triangles of a geometry.
 * @return the vertex each of the engine's points is of, as vertexOfEach() gives them
 **/
std::vector<Index> pointsOf(const v3d::brep::BRep& mesh, attachment::Mesh* made) {
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    const std::vector<std::vector<glm::vec2>> held = uvsOf(mesh);
    // each corner of each triangle, as a vertex and the place of its UV among that vertex's
    std::vector<std::pair<Index, std::size_t>> corners;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        std::map<Index, std::size_t> places;
        for (const Index corner : v3d::brep::faceLoop(mesh, face)) {
            const Index vertex = mesh.edge(corner)->vertex();
            places[vertex] = static_cast<std::size_t>(std::ranges::find(held[vertex], uvs[corner]) - held[vertex].begin());
        }
        for (const std::array<Index, 3>& triangle : v3d::brep::triangulateFace(mesh, face)) {
            for (const Index vertex : triangle) {
                corners.emplace_back(vertex, places.at(vertex));
            }
        }
    }
    std::vector<Index> vertices;
    std::vector<std::size_t> first(held.size(), 0);
    for (Index vertex = 0; vertex < held.size(); vertex++) {
        first[vertex] = vertices.size();
        for (const glm::vec2& uv : held[vertex]) {
            vertices.push_back(vertex);
            made->uvs.emplace_back(uv.x, 1.0F - uv.y);
        }
    }
    made->triangles.reserve(corners.size());
    for (const auto& [vertex, place] : corners) {
        made->triangles.push_back(static_cast<std::uint16_t>(first[vertex] + place));
    }
    return vertices;
}

/**
 * The shares scaled to sum to one, without those that are nothing.
 **/
Shares whole(Shares shares) {
    std::erase_if(shares, [](const attachment::Vertices::Influence& each) { return each.weight <= 0.0F; });
    float sum = 0.0F;
    for (const attachment::Vertices::Influence& each : shares) {
        sum += each.weight;
    }
    for (attachment::Vertices::Influence& each : shares) {
        each.weight /= sum;
    }
    return shares;
}

/**
 * The binds in the engine's form, in their order, or a failure when the rig has not one of the
 * joints.
 **/
template <typename Bind>
std::expected<std::vector<attachment::Vertices::Bind>, v3d::type::Failure> bindsOf(const std::vector<Bind>& binds, const Places& joints) {
    std::vector<attachment::Vertices::Bind> made;
    for (const Bind& bind : binds) {
        const std::optional<std::size_t> joint = joints.of(bind.joint);
        if (!joint) {
            return v3d::type::fail("is bound to a joint that is not in the figure");
        }
        made.push_back({ .joint = static_cast<std::uint16_t>(*joint), .matrix = bind.matrix });
    }
    return made;
}

/**
 * Points in the engine's form.
 *
 * @param points in the space of the slot's joint
 * @param binds none for points that follow the slot's joint alone
 * @param shares one for each point, of the joints that are bound. Without binds it is not read
 * @param moved receives what each point was moved by from the space of the slot's joint, unless it
 *        is null
 **/
attachment::Vertices placed(const std::vector<glm::vec2>& points, const std::vector<attachment::Vertices::Bind>& binds, const std::vector<Shares>& shares,
    const Standing& standing, const Places& joints, std::vector<glm::mat3>* moved = nullptr) {
    attachment::Vertices made{ .positions = {}, .influences = {}, .binds = binds };
    if (binds.empty()) {
        for (const glm::vec2& point : points) {
            made.positions.emplace_back(standing.setup * glm::vec3(point, 1.0F));
        }
        if (moved != nullptr) {
            moved->assign(points.size(), standing.setup);
        }
        return made;
    }
    const std::uint16_t own = static_cast<std::uint16_t>(joints.of(standing.joint).value_or(0));
    const auto bound = std::ranges::find(binds, own, &attachment::Vertices::Bind::joint);
    bool held = bound != binds.end();
    // from where a point stands on the slot's joint to the space the binds are measured from
    const glm::mat3 standingOn = held ? glm::inverse(bound->matrix) : glm::mat3(1.0F);
    for (std::size_t each = 0; each < points.size(); each++) {
        const glm::vec3 at(points[each], 1.0F);
        const Shares found = whole(shares[each]);
        if (found.empty() && !held) {
            made.binds.push_back({ .joint = own, .matrix = glm::mat3(1.0F) });
            held = true;
        }
        made.positions.emplace_back(found.empty() ? standingOn * at : at);
        if (moved != nullptr) {
            moved->push_back(found.empty() ? standingOn : glm::mat3(1.0F));
        }
        made.influences.push_back(found.empty() ? Shares{ { .joint = own, .weight = 1.0F } } : found);
    }
    return made;
}

/**
 * Some vertices of a geometry in the engine's form.
 * @param groups the geometry's weight groups that are bound, each to a joint of the rig
 * @param moved as placed() fills it
 **/
std::expected<attachment::Vertices, v3d::type::Failure> verticesOf(const v3d::brep::BRep& geometry, const std::vector<item::flat::Mesh::Bind>& groups,
    const std::vector<Index>& vertices, const Standing& standing, const Places& joints, std::vector<glm::mat3>* moved = nullptr) {
    return bindsOf(groups, joints).transform([&](const std::vector<attachment::Vertices::Bind>& binds) {
        std::map<Index, std::uint16_t> bound;
        for (std::size_t each = 0; each < binds.size(); each++) {
            const auto group = std::ranges::find(geometry.groups(), groups[each].group);
            bound[static_cast<Index>(group - geometry.groups().begin())] = binds[each].joint;
        }
        const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        std::vector<glm::vec2> points;
        std::vector<Shares> shares;
        for (const Index vertex : vertices) {
            points.emplace_back(geometry.vertex(vertex)->point());
            Shares& held = shares.emplace_back();
            for (const v3d::brep::weight::Influence& each : weights == nullptr ? v3d::brep::weight::Influences() : (*weights)[vertex]) {
                if (const auto joint = bound.find(each.group); joint != bound.end()) {
                    held.push_back({ .joint = joint->second, .weight = each.weight });
                }
            }
        }
        return placed(points, binds, shares, standing, joints, moved);
    });
}

/**
 * Give the engine's mesh the targets of a geometry.
 *
 * @param vertices the vertex each of the mesh's points is of
 * @param moved what each of the mesh's points was moved by from where the geometry has it
 **/
void addTargets(const v3d::brep::BRep& geometry, const std::vector<Index>& vertices, const std::vector<glm::mat3>& moved, attachment::Mesh* mesh) {
    for (const std::string& name : deform::targetsOf(geometry.attributes())) {
        const deform::PerPoint& offsets = *deform::targetNamed(geometry.attributes(), name);
        std::vector<glm::vec2>& target = mesh->targets.emplace_back();
        mesh->targetNames.push_back(name);
        for (std::size_t point = 0; point < vertices.size(); point++) {
            target.emplace_back(moved[point] * glm::vec3(glm::vec2(offsets[vertices[point]]), 0.0F));
        }
    }
}

};  // namespace

/**
 **/
std::expected<attachment::Mesh, v3d::type::Failure> shapeOf(const item::flat::Mesh& mesh, const Standing& standing, const Places& joints) {
    attachment::Mesh made;
    const std::vector<Index> vertices = pointsOf(*mesh.geometry, &made);
    std::vector<glm::mat3> moved;
    return verticesOf(*mesh.geometry, mesh.binds, vertices, standing, joints, &moved).transform([&](const attachment::Vertices& placed) {
        made.vertices = placed;
        addTargets(*mesh.geometry, vertices, moved, &made);
        return made;
    });
}

/**
 **/
std::vector<Index> vertexOfEach(const v3d::brep::BRep& mesh) {
    const std::vector<std::vector<glm::vec2>> held = uvsOf(mesh);
    std::vector<Index> vertices;
    for (Index vertex = 0; vertex < held.size(); vertex++) {
        vertices.insert(vertices.end(), held[vertex].size(), vertex);
    }
    return vertices;
}

/**
 **/
std::expected<attachment::Vertices, v3d::type::Failure> polygonOf(const v3d::brep::BRep& geometry, const std::vector<item::flat::Mesh::Bind>& binds,
    const Standing& standing, const Places& joints) {
    return verticesOf(geometry, binds, item::flat::outline::loopOf(geometry), standing, joints);
}

/**
 **/
std::expected<attachment::Vertices, v3d::type::Failure> controlsOf(const item::flat::outline::Path& path, const Standing& standing, const Places& joints) {
    return bindsOf(path.binds, joints).transform([&](const std::vector<attachment::Vertices::Bind>& binds) {
        std::vector<glm::vec2> points;
        for (const v3d::curve::BezierPoint& point : std::get<v3d::curve::Bezier>(path.curve.shape).points) {
            points.emplace_back(point.left);
            points.emplace_back(point.position);
            points.emplace_back(point.right);
        }
        std::vector<Shares> shares(points.size());
        for (std::size_t control = 0; control < path.influences.size(); control++) {
            for (const item::flat::outline::Path::Influence& each : path.influences[control]) {
                const auto bind = std::ranges::find(path.binds, each.joint, &item::flat::outline::Path::Bind::joint);
                if (bind != path.binds.end()) {
                    shares[control].push_back({ .joint = binds[static_cast<std::size_t>(bind - path.binds.begin())].joint, .weight = each.weight });
                }
            }
        }
        return placed(points, binds, shares, standing, joints);
    });
}

/**
 **/
std::vector<float> lengthsOf(const item::flat::outline::Path& path, const attachment::Vertices& controls, const std::vector<glm::mat3>& setup) {
    std::vector<glm::mat3> moves(setup.size(), glm::mat3(1.0F));
    for (const attachment::Vertices::Bind& bind : controls.binds) {
        moves[bind.joint] = setup[bind.joint] * bind.matrix;
    }
    const auto at = [&controls, &moves](std::size_t control) {
        const glm::vec3 point(controls.positions[control], 1.0F);
        if (controls.influences.empty()) {
            return glm::vec3(glm::vec2(point), 0.0F);
        }
        glm::vec2 sum(0.0F);
        for (const attachment::Vertices::Influence& each : controls.influences[control]) {
            sum += each.weight * glm::vec2(moves[each.joint] * point);
        }
        return glm::vec3(sum, 0.0F);
    };
    v3d::curve::Bezier stood;
    for (std::size_t control = 0; control + 2 < controls.positions.size(); control += item::flat::outline::Path::CONTROLS) {
        stood.points.push_back({ .position = at(control + 1), .left = at(control), .right = at(control + 2) });
    }
    const v3d::curve::Measured measured(v3d::curve::Curve{ .shape = stood, .closed = path.curve.closed });
    std::vector<float> lengths;
    lengths.reserve(measured.segments());
    for (std::size_t segment = 0; segment < measured.segments(); segment++) {
        lengths.push_back(measured.along(segment, 1.0F) - measured.along(segment, 0.0F));
    }
    return lengths;
}

};  // namespace v3d::editor::scene::figure
