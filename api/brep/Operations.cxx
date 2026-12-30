/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Operations.h"

#include <api/brep/internal/Kept.h>
#include <api/brep/internal/Merged.h>
#include <api/brep/internal/Quad.h>
#include <api/brep/internal/Rim.h>
#include <api/brep/internal/Sides.h>
#include <api/type/Failure.h>

#include "Attributes.h"
#include "Layer.h"
#include "BRep.h"
#include "Face.h"
#include "HalfEdge.h"
#include "Index.h"
#include "Topology.h"
#include "Vertex.h"

#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep {

namespace {

/** The copy of each corner on a region's outline, by region and corner. **/
using Copies = std::map<std::pair<std::size_t, Index>, Index>;

/**
 * The half edge before one in its face's loop, or INVALID_ID when it is in no loop.
 **/
Index previousIn(const BRep& mesh, Index edge) {
    const std::vector<Index> loop = faceLoop(mesh, mesh.edge(edge)->face());
    for (std::size_t entry = 0; entry < loop.size(); entry++) {
        if (loop[entry] == edge) {
            return loop[(entry + loop.size() - 1) % loop.size()];
        }
    }
    return INVALID_ID;
}

/**
 * Cut one half edge in two at a vertex halfway along it. The half edge then ends at the vertex,
 * and a new half edge in the same face carries on from there to the vertex the cut half edge
 * ended at.
 *
 * The new half edge takes the corner the cut one had, since it now ends where that corner is.
 * The cut one's corner, at the vertex, is halfway between the corners at either end. A half edge
 * in no loop keeps its corner's values.
 *
 * @param numbered the numbered edge the new half edge names, or nothing for a new one
 * @return the new half edge
 **/
Index cut(BRep* mesh, Index edge, Index vertex, std::optional<Index> numbered) {
    const Index previous = previousIn(*mesh, edge);
    const HalfEdge& old = *mesh->edge(edge);
    HalfEdge rest(old.vertex());
    rest.face(old.face());
    rest.next(old.next());
    rest.fullEdge(numbered.value_or(INVALID_ID));
    const Index added = mesh->addEdge(rest);
    // the add may have moved the array, so the half edge is looked up again
    mesh->edge(edge)->vertex(vertex);
    mesh->edge(edge)->next(added);
    mesh->attributes().copyPart(Domain::Corner, edge, added);
    if (previous != INVALID_ID) {
        mesh->attributes().blend(Domain::Corner, { Attributes::Blend{ .into = edge, .from = { { previous, 0.5F }, { added, 0.5F } } } });
    }
    return added;
}

/**
 * Where in a loop the half edge that ends at a vertex is.
 **/
std::optional<std::size_t> arriving(const BRep& mesh, const std::vector<Index>& loop, Index vertex) {
    for (std::size_t entry = 0; entry < loop.size(); entry++) {
        if (mesh.edge(loop[entry])->vertex() == vertex) {
            return entry;
        }
    }
    return std::nullopt;
}

/**
 * Group faces into regions. Two faces are in one region when they share an edge, directly or
 * through other faces of the set.
 *
 * @return the region of each face of the set, by face index
 **/
std::map<Index, std::size_t> regions(const BRep& mesh, const std::vector<Index>& faces) {
    const std::set<Index> chosen(faces.begin(), faces.end());
    std::map<Index, std::size_t> region;
    std::size_t count = 0;
    for (const Index start : chosen) {
        if (region.contains(start)) {
            continue;
        }
        std::vector<Index> open{start};
        region[start] = count;
        while (!open.empty()) {
            const Index face = open.back();
            open.pop_back();
            for (const Index edge : faceLoop(mesh, face)) {
                const Index pair = mesh.edge(edge)->pair();
                if (pair == INVALID_ID || mesh.edge(pair) == nullptr) {
                    continue;
                }
                const Index beside = mesh.edge(pair)->face();
                if (chosen.contains(beside) && !region.contains(beside)) {
                    region[beside] = count;
                    open.push_back(beside);
                }
            }
        }
        count++;
    }
    return region;
}

/**
 * The half edge of a region's outline that leaves the vertex an outline half edge ends at. It is
 * found by turning about the vertex through the region's faces until the next edge crosses out
 * of the region.
 **/
Index outlineAfter(const BRep& mesh, const std::map<Index, std::size_t>& region, Index edge) {
    Index leaving = mesh.edge(edge)->next();
    for (std::size_t turn = 0; turn < mesh.edgeCount() && leaving != INVALID_ID; turn++) {
        const Index back = mesh.edge(leaving)->pair();
        if (back == INVALID_ID || !region.contains(mesh.edge(back)->face())) {
            return leaving;
        }
        leaving = mesh.edge(back)->next();
    }
    return INVALID_ID;
}

/**
 * The outline of every region, in the order of the faces and then of their loops.
 **/
std::vector<internal::Rim> outline(const BRep& mesh, const std::map<Index, std::size_t>& region) {
    std::vector<internal::Rim> rims;
    for (const auto& [face, group] : region) {
        const std::vector<Index> loop = faceLoop(mesh, face);
        for (std::size_t entry = 0; entry < loop.size(); entry++) {
            const Index outside = mesh.edge(loop[entry])->pair();
            if (outside != INVALID_ID && region.contains(mesh.edge(outside)->face())) {
                continue;
            }
            internal::Rim rim;
            rim.edge = loop[entry];
            rim.previous = loop[(entry + loop.size() - 1) % loop.size()];
            rim.from = mesh.edge(rim.previous)->vertex();
            rim.to = mesh.edge(loop[entry])->vertex();
            rim.outside = outside;
            rim.after = outlineAfter(mesh, region, loop[entry]);
            rim.region = group;
            rims.push_back(rim);
        }
    }
    return rims;
}

/**
 * Copy each corner on a region's outline once for that region, and move the region's faces onto
 * the copies.
 **/
Copies copyCorners(BRep* mesh, const std::map<Index, std::size_t>& region, const std::vector<internal::Rim>& rims) {
    Copies copies;
    for (const internal::Rim& rim : rims) {
        for (const Index corner : {rim.from, rim.to}) {
            if (!copies.contains({rim.region, corner})) {
                const Index copy = mesh->addVertex(Vertex(mesh->vertex(corner)->point()));
                mesh->attributes().copyPart(Domain::Point, corner, copy);
                copies[{rim.region, corner}] = copy;
            }
        }
    }
    for (const auto& [face, group] : region) {
        for (const Index edge : faceLoop(*mesh, face)) {
            const auto copy = copies.find({group, mesh->edge(edge)->vertex()});
            if (copy != copies.end()) {
                mesh->edge(edge)->vertex(copy->second);
            }
        }
    }
    return copies;
}

/**
 * Add a half edge ending at a vertex, naming a numbered edge, or a new one for nothing.
 **/
Index addHalfEdge(BRep* mesh, Index vertex, std::optional<Index> numbered) {
    HalfEdge half(vertex);
    half.fullEdge(numbered.value_or(INVALID_ID));
    return mesh->addEdge(half);
}

/**
 * The quad of a ring for one outline half edge, which runs from a to b. Its four sides are b' to
 * a' beside the region's half edge, a' down to a, a to b beside the half edge outside, and b up
 * to b'. It is paired with the two half edges it lies beside, and not yet with the quads beside
 * it.
 *
 * The edge beside the half edge outside keeps the outline's numbered edge, and the region's half
 * edge and the side beside it share a new one, which takes the outline's values. The falling and
 * rising sides name the numbered edges given, which a neighbouring quad made already holds, or
 * new ones for nothing.
 *
 * The quad takes the values of the region's face. Its corners at a and a' take the face's corner
 * at a. Its corners at b and b' take the face's corner at b. Its values therefore run along the
 * outline and do not change up the extrusion.
 **/
internal::Quad ringQuad(BRep* mesh, const internal::Rim& rim, const Copies& copies, const internal::Sides& sides) {
    const Index kept = mesh->edge(rim.edge)->fullEdge();
    const Index along = mesh->addEdge(HalfEdge(copies.at({rim.region, rim.from})));
    const Index falling = addHalfEdge(mesh, rim.from, sides.falling);
    const Index below = addHalfEdge(mesh, rim.to, kept);
    const Index rising = addHalfEdge(mesh, copies.at({rim.region, rim.to}), sides.rising);
    mesh->edge(rim.edge)->fullEdge(mesh->edge(along)->fullEdge());
    mesh->attributes().copyPart(Domain::Edge, kept, mesh->edge(along)->fullEdge());
    const Index face = mesh->addFace(Face(glm::vec3(0.0F), along));
    mesh->attributes().copyPart(Domain::Face, mesh->edge(rim.edge)->face(), face);
    mesh->attributes().copyPart(Domain::Corner, rim.previous, along);
    mesh->attributes().copyPart(Domain::Corner, rim.previous, falling);
    mesh->attributes().copyPart(Domain::Corner, rim.edge, below);
    mesh->attributes().copyPart(Domain::Corner, rim.edge, rising);
    const std::vector<Index> around{along, falling, below, rising};
    for (std::size_t side = 0; side < around.size(); side++) {
        mesh->edge(around[side])->next(around[(side + 1) % around.size()]);
        mesh->edge(around[side])->face(face);
    }
    mesh->edge(along)->pair(rim.edge);
    mesh->edge(rim.edge)->pair(along);
    if (rim.outside != INVALID_ID) {
        mesh->edge(below)->pair(rim.outside);
        mesh->edge(rim.outside)->pair(below);
    }
    return internal::Quad{.face = face, .falling = falling, .rising = rising};
}

/**
 * The half edges that keep a length once the merged vertices are one, by index. Each is followed
 * by the next kept half edge of its face. A face left with fewer than three is dropped whole.
 **/
std::map<Index, internal::Kept> collapse(const BRep& mesh, const std::set<Index>& merged, Index keep) {
    const auto into = [&merged, keep](Index vertex) { return merged.contains(vertex) ? keep : vertex; };
    std::map<Index, internal::Kept> kept;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<Index> loop = faceLoop(mesh, face);
        std::vector<Index> left;
        std::vector<internal::Kept> parts;
        for (std::size_t entry = 0; entry < loop.size(); entry++) {
            const Index from = into(mesh.edge(loop[(entry + loop.size() - 1) % loop.size()])->vertex());
            const Index to = into(mesh.edge(loop[entry])->vertex());
            if (from != to) {
                left.push_back(loop[entry]);
                parts.push_back(internal::Kept{.face = face, .from = from, .to = to});
            }
        }
        if (left.size() < 3) {
            continue;
        }
        for (std::size_t entry = 0; entry < left.size(); entry++) {
            parts[entry].next = left[(entry + 1) % left.size()];
            kept[left[entry]] = parts[entry];
        }
    }
    return kept;
}

/** A new index for each index of a set, keeping their order. **/
std::map<Index, Index> renumber(const std::set<Index>& used) {
    std::map<Index, Index> renumbered;
    for (const Index old : used) {
        renumbered[old] = static_cast<Index>(renumbered.size());
    }
    return renumbered;
}

/**
 * The arrays of a mesh with only the kept half edges, the faces they are in and the vertices
 * they end at, each renumbered in order. Each half edge pairs with the one that runs the other way
 * between the same two vertices. The merged vertex takes the average of the merged vertices'
 * values.
 *
 * @return why there are none: two half edges run the same way between two vertices, which is an
 *         edge shared by more than two faces, or no half edge ends at the merged vertex
 **/
std::expected<internal::Merged, v3d::type::Failure> compact(const BRep& mesh, const std::map<Index, internal::Kept>& kept, const std::set<Index>& chosen,
    const glm::vec3& centre) {
    const Index keep = *chosen.begin();
    std::set<Index> vertices;
    std::set<Index> edges;
    std::set<Index> faces;
    std::map<Index, Index> firstOf;
    std::map<std::pair<Index, Index>, std::vector<Index>> between;
    for (const auto& [edge, part] : kept) {
        vertices.insert(part.to);
        edges.insert(edge);
        faces.insert(part.face);
        firstOf.try_emplace(part.face, edge);
        between[{part.from, part.to}].push_back(edge);
    }
    if (!vertices.contains(keep)) {
        return v3d::type::fail("it would leave nothing at the merged point");
    }
    const std::map<Index, Index> vertexOf = renumber(vertices);
    const std::map<Index, Index> edgeOf = renumber(edges);
    const std::map<Index, Index> faceOf = renumber(faces);

    internal::Merged merged;
    merged.vertex = vertexOf.at(keep);
    for (const Index old : vertices) {
        merged.arrays.vertices.emplace_back(old == keep ? centre : mesh.vertex(old)->point());
    }
    // a pair is given one numbered edge, which keeps the values of the first of its half edges
    std::vector<Index> numberedFrom;
    for (const auto& [old, part] : kept) {
        if (between.at({part.from, part.to}).size() > 1) {
            return v3d::type::fail("it would leave an edge shared by more than two faces");
        }
        const auto back = between.find({part.to, part.from});
        HalfEdge edge(vertexOf.at(part.to));
        edge.face(faceOf.at(part.face));
        edge.next(edgeOf.at(part.next));
        edge.pair(back == between.end() ? INVALID_ID : edgeOf.at(back->second.front()));
        if (edge.pair() != INVALID_ID && edge.pair() < merged.arrays.edges.size()) {
            edge.fullEdge(merged.arrays.edges[edge.pair()].fullEdge());
        } else {
            edge.fullEdge(static_cast<Index>(numberedFrom.size()));
            numberedFrom.push_back(mesh.edge(old)->fullEdge());
        }
        merged.arrays.edges.push_back(edge);
    }
    for (const Index old : faces) {
        merged.arrays.faces.emplace_back(mesh.face(old)->normal(), edgeOf.at(firstOf.at(old)));
    }
    merged.arrays.fullEdges = numberedFrom.size();
    merged.arrays.attributes = mesh.attributes();
    merged.arrays.slots = mesh.slots();
    merged.arrays.groups = mesh.groups();
    Attributes::Blend average{ .into = keep, .from = {} };
    for (const Index vertex : chosen) {
        average.from.push_back({ vertex, 1.0F / static_cast<float>(chosen.size()) });
    }
    merged.arrays.attributes.blend(Domain::Point, { average });
    merged.arrays.attributes.select(Domain::Point, std::vector<Index>(vertices.begin(), vertices.end()));
    merged.arrays.attributes.select(Domain::Corner, std::vector<Index>(edges.begin(), edges.end()));
    merged.arrays.attributes.select(Domain::Face, std::vector<Index>(faces.begin(), faces.end()));
    merged.arrays.attributes.select(Domain::Edge, numberedFrom);
    return merged;
}

/**
 * Move the values of an inset face's points and corners a fraction of the way toward their
 * averages, as its points move toward its centre. The ring's corners at the face's points take
 * the face's corner at the same point, so the ring stays joined to the face.
 *
 * @param face the inset face, each of whose points only it and its ring use
 * @param ring the ring's quads
 **/
void moveValuesInward(BRep* mesh, Index face, const std::vector<Index>& ring, float fraction) {
    const std::vector<Index> loop = faceLoop(*mesh, face);
    const float share = fraction / static_cast<float>(loop.size());
    std::vector<Attributes::Blend> points;
    std::vector<Attributes::Blend> corners;
    std::map<Index, Index> cornerAt;
    for (const Index edge : loop) {
        const Index point = mesh->edge(edge)->vertex();
        // the part itself comes first, so a value that cannot be blended keeps its own
        Attributes::Blend toPoint{ .into = point, .from = { { point, 1.0F - fraction } } };
        Attributes::Blend toCorner{ .into = edge, .from = { { edge, 1.0F - fraction } } };
        for (const Index other : loop) {
            toPoint.from.push_back({ mesh->edge(other)->vertex(), share });
            toCorner.from.push_back({ other, share });
        }
        points.push_back(toPoint);
        corners.push_back(toCorner);
        cornerAt[point] = edge;
    }
    mesh->attributes().blend(Domain::Point, points);
    mesh->attributes().blend(Domain::Corner, corners);
    for (const Index quad : ring) {
        for (const Index edge : faceLoop(*mesh, quad)) {
            const auto inner = cornerAt.find(mesh->edge(edge)->vertex());
            if (inner != cornerAt.end()) {
                mesh->attributes().copyPart(Domain::Corner, inner->second, edge);
            }
        }
    }
}

/**
 * Why an operation on faces cannot run, when one of them is not there.
 **/
std::expected<void, v3d::type::Failure> facesThere(const BRep& mesh, const std::vector<Index>& faces) {
    for (const Index face : faces) {
        if (mesh.face(face) == nullptr) {
            return v3d::type::fail("the mesh holds no face " + std::to_string(face));
        }
    }
    return {};
}

};  // namespace

std::expected<Index, v3d::type::Failure> splitEdge(BRep & mesh, Index edge) {
    if (mesh.edge(edge) == nullptr) {
        return v3d::type::fail("the mesh holds no half edge " + std::to_string(edge));
    }
    const std::vector<Index> loop = faceLoop(mesh, mesh.edge(edge)->face());
    std::size_t entry = 0;
    while (entry < loop.size() && loop[entry] != edge) {
        entry++;
    }
    const std::optional<Segment> segment = entry < loop.size() ? loopSegment(mesh, loop, entry) : std::nullopt;
    if (!segment) {
        return v3d::type::fail("half edge " + std::to_string(edge) + " is not in a loop whose vertices the mesh holds");
    }

    // the new vertex and the new corners either side of it are halfway along the edge, so each
    // takes the values between its ends. Both parts of the edge keep its values
    const Index previous = loop[(entry + loop.size() - 1) % loop.size()];
    const Index middle = mesh.addVertex(Vertex((segment->from + segment->to) * 0.5F));
    mesh.attributes().blend(Domain::Point,
        { Attributes::Blend{ .into = middle, .from = { { mesh.edge(previous)->vertex(), 0.5F }, { mesh.edge(edge)->vertex(), 0.5F } } } });
    const Index pair = mesh.edge(edge)->pair();
    const Index beyond = cut(&mesh, edge, middle, std::nullopt);
    mesh.attributes().copyPart(Domain::Edge, mesh.edge(edge)->fullEdge(), mesh.edge(beyond)->fullEdge());
    if (pair == INVALID_ID) {
        return middle;
    }

    // the pair runs the other way, so its first part meets this edge's second part and its
    // second part meets this edge's first. The half edge's part keeps the numbered edge, and
    // the part beyond it has the new one
    const Index back = cut(&mesh, pair, middle, mesh.edge(edge)->fullEdge());
    mesh.edge(pair)->fullEdge(mesh.edge(beyond)->fullEdge());
    mesh.edge(edge)->pair(back);
    mesh.edge(back)->pair(edge);
    mesh.edge(beyond)->pair(pair);
    mesh.edge(pair)->pair(beyond);
    return middle;
}

std::expected<Index, v3d::type::Failure> splitFace(BRep & mesh, Index face, Index first, Index second) {
    if (mesh.face(face) == nullptr) {
        return v3d::type::fail("the mesh holds no face " + std::to_string(face));
    }
    if (first == second) {
        return v3d::type::fail("a face is split between two corners, and vertex " + std::to_string(first) + " was given twice");
    }
    const std::vector<Index> loop = faceLoop(mesh, face);
    const std::optional<std::size_t> intoFirst = arriving(mesh, loop, first);
    const std::optional<std::size_t> intoSecond = arriving(mesh, loop, second);
    if (!intoFirst || !intoSecond) {
        return v3d::type::fail("vertex " + std::to_string(intoFirst ? second : first) + " is not a corner of face " + std::to_string(face));
    }
    const std::size_t size = loop.size();
    const Index outOfFirst = loop[(*intoFirst + 1) % size];
    const Index outOfSecond = loop[(*intoSecond + 1) % size];
    if (mesh.edge(outOfFirst)->vertex() == second || mesh.edge(outOfSecond)->vertex() == first) {
        return v3d::type::fail("vertices " + std::to_string(first) + " and " + std::to_string(second) + " are next to each other on face " +
            std::to_string(face));
    }

    // the new edge, one half running each way between the two corners
    const Index across = mesh.addEdge(HalfEdge(second));
    const Index returning = addHalfEdge(&mesh, first, mesh.edge(across)->fullEdge());
    const Index added = mesh.addFace(Face(glm::vec3(0.0F), returning));
    mesh.edge(across)->pair(returning);
    mesh.edge(returning)->pair(across);

    // the face keeps the corners from the second round to the first, closed by the edge
    // from first to second
    mesh.edge(loop[*intoFirst])->next(across);
    mesh.edge(across)->next(outOfSecond);
    mesh.edge(across)->face(face);
    mesh.face(face)->edge(across);

    // the new face holds the corners from the first round to the second, closed by the edge
    // from second back to first
    mesh.edge(loop[*intoSecond])->next(returning);
    mesh.edge(returning)->next(outOfFirst);
    for (std::size_t step = 1; step <= size; step++) {
        const Index part = loop[(*intoFirst + step) % size];
        mesh.edge(part)->face(added);
        if (part == loop[*intoSecond]) {
            break;
        }
    }
    mesh.edge(returning)->face(added);

    // the new face takes the face's values, and each half of the new edge the face's corner at
    // the vertex it ends at. The new edge keeps the type's zero
    mesh.attributes().copyPart(Domain::Face, face, added);
    mesh.attributes().copyPart(Domain::Corner, loop[*intoSecond], across);
    mesh.attributes().copyPart(Domain::Corner, loop[*intoFirst], returning);

    mesh.face(face)->normal(newellNormal(mesh, face));
    mesh.face(added)->normal(newellNormal(mesh, added));
    return added;
}

std::expected<std::vector<Index>, v3d::type::Failure> extrudeFaces(BRep & mesh, const std::vector<Index> & faces) {
    if (const std::expected<void, v3d::type::Failure> there = facesThere(mesh, faces); !there) {
        return std::unexpected(there.error());
    }
    const std::map<Index, std::size_t> region = regions(mesh, faces);
    const std::vector<internal::Rim> rims = outline(mesh, region);
    const Copies copies = copyCorners(&mesh, region, rims);

    // the edge rising at a corner is the one the next quad round the outline falls down
    std::map<Index, std::size_t> quadOf;
    for (std::size_t index = 0; index < rims.size(); index++) {
        quadOf[rims[index].edge] = index;
    }
    std::vector<std::optional<std::size_t>> nextOf(rims.size());
    std::vector<std::optional<std::size_t>> previousOf(rims.size());
    for (std::size_t index = 0; index < rims.size(); index++) {
        const auto next = quadOf.find(rims[index].after);
        if (next != quadOf.end()) {
            nextOf[index] = next->second;
            previousOf[next->second] = index;
        }
    }

    // a side that pairs with a quad already made names that quad's numbered edge
    std::vector<internal::Quad> quads;
    for (std::size_t index = 0; index < rims.size(); index++) {
        internal::Sides sides;
        if (previousOf[index] && *previousOf[index] < index) {
            sides.falling = mesh.edge(quads[*previousOf[index]].rising)->fullEdge();
        }
        if (nextOf[index] && *nextOf[index] < index) {
            sides.rising = mesh.edge(quads[*nextOf[index]].falling)->fullEdge();
        }
        quads.push_back(ringQuad(&mesh, rims[index], copies, sides));
    }

    std::vector<Index> ring;
    for (std::size_t index = 0; index < rims.size(); index++) {
        const auto next = quadOf.find(rims[index].after);
        if (next != quadOf.end()) {
            mesh.edge(quads[index].rising)->pair(quads[next->second].falling);
            mesh.edge(quads[next->second].falling)->pair(quads[index].rising);
        }
        ring.push_back(quads[index].face);
    }
    for (const Index quad : ring) {
        mesh.face(quad)->normal(newellNormal(mesh, quad));
    }
    return ring;
}

std::expected<std::vector<Index>, v3d::type::Failure> insetFaces(BRep & mesh, const std::vector<Index> & faces, float fraction) {
    if (const std::expected<void, v3d::type::Failure> there = facesThere(mesh, faces); !there) {
        return std::unexpected(there.error());
    }
    std::vector<Index> ring;
    for (const Index face : faces) {
        const glm::vec3 middle = center(mesh, face);
        // a face alone is a region whose every corner is on its outline, so every corner it
        // holds after the extrude is a copy only it uses
        const std::vector<Index> quads = extrudeFaces(mesh, {face}).value_or(std::vector<Index>{});
        for (const Index edge : faceLoop(mesh, face)) {
            Vertex* corner = mesh.vertex(mesh.edge(edge)->vertex());
            corner->point(glm::mix(corner->point(), middle, fraction));
        }
        moveValuesInward(&mesh, face, quads, fraction);
        mesh.face(face)->normal(newellNormal(mesh, face));
        for (const Index quad : quads) {
            mesh.face(quad)->normal(newellNormal(mesh, quad));
            ring.push_back(quad);
        }
    }
    return ring;
}

std::expected<Index, v3d::type::Failure> mergeVertices(BRep & mesh, const std::vector<Index> & vertices) {
    const std::set<Index> chosen(vertices.begin(), vertices.end());
    if (chosen.size() < 2) {
        return v3d::type::fail("a merge needs at least two vertices, and " + std::to_string(chosen.size()) + (chosen.size() == 1 ? " was given" : " were given"));
    }
    glm::vec3 sum(0.0F);
    for (const Index vertex : chosen) {
        if (mesh.vertex(vertex) == nullptr) {
            return v3d::type::fail("the mesh holds no vertex " + std::to_string(vertex));
        }
        sum += mesh.vertex(vertex)->point();
    }
    const Index keep = *chosen.begin();
    const std::expected<internal::Merged, v3d::type::Failure> merged = compact(mesh, collapse(mesh, chosen, keep), chosen, sum / static_cast<float>(chosen.size()));
    if (!merged) {
        return std::unexpected(merged.error());
    }

    // the strict check finds a face that meets itself, which the compaction lets through
    const BRep::Snapshot before = mesh.snapshot();
    mesh.restore(merged->arrays);
    for (const Index face : facesAround(mesh, merged->vertex)) {
        mesh.face(face)->normal(newellNormal(mesh, face));
    }
    if (const std::expected<void, v3d::type::Failure> sound = mesh.validateStrict(); !sound) {
        mesh.restore(before);
        return v3d::type::fail("it would leave a mesh that is not sound: " + sound.error().reason);
    }
    return merged->vertex;
}

};  // namespace v3d::brep
