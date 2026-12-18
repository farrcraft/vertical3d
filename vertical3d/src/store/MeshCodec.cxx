/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MeshCodec.h"

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Blob.h"
#include "Buffer.h"
#include "Bytes.h"
#include "Codec.h"
#include "Cursor.h"
#include "Payload.h"
#include "Records.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store {
/**
 **/
std::vector<Buffer> MeshCodec::encode(const v3d::brep::BRep& mesh) {
    Buffer vertices{ .role = "vertices", .count = mesh.vertexCount() };
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        put(&vertices.data, mesh.vertex(id)->point());
    }
    Buffer edges{ .role = "edges", .count = mesh.edgeCount() };
    for (v3d::brep::Index id = 0; id < mesh.edgeCount(); id++) {
        const v3d::brep::HalfEdge* edge = mesh.edge(id);
        put(&edges.data, edge->vertex());
        put(&edges.data, edge->face());
        put(&edges.data, edge->pair());
        put(&edges.data, edge->next());
    }
    Buffer faces{ .role = "faces", .count = mesh.faceCount() };
    for (v3d::brep::Index id = 0; id < mesh.faceCount(); id++) {
        const v3d::brep::Face* face = mesh.face(id);
        put(&faces.data, face->normal());
        put(&faces.data, face->edge());
    }
    return { vertices, edges, faces };
}

/**
 **/
std::expected<void, v3d::type::Failure> MeshCodec::decode(const Blobs& blobs, v3d::brep::BRep* mesh) {
    if (blobs.size() != 3 || !blobs.contains("vertices") || !blobs.contains("edges") || !blobs.contains("faces")) {
        return v3d::type::fail("it does not have exactly its vertices, edges and faces");
    }
    const Blob& vertices = blobs.at("vertices");
    const Blob& edges = blobs.at("edges");
    const Blob& faces = blobs.at("faces");
    const std::expected<void, v3d::type::Failure> fits = sized(vertices, VERTEX_SIZE, "vertices")
        .and_then([&]() { return sized(edges, EDGE_SIZE, "edges"); })
        .and_then([&]() { return sized(faces, FACE_SIZE, "faces"); });
    if (!fits) {
        return fits;
    }

    Cursor points(vertices.data);
    for (std::int64_t entry = 0; entry < vertices.count; entry++) {
        const glm::vec3 point = points.vector();
        if (!finite(point)) {
            return v3d::type::fail("a vertex is not a finite point");
        }
        mesh->addVertex(v3d::brep::Vertex(point));
    }
    Cursor halves(edges.data);
    for (std::int64_t entry = 0; entry < edges.count; entry++) {
        v3d::brep::HalfEdge edge;
        edge.vertex(halves.next<std::uint32_t>());
        edge.face(halves.next<std::uint32_t>());
        edge.pair(halves.next<std::uint32_t>());
        edge.next(halves.next<std::uint32_t>());
        mesh->addEdge(edge);
    }
    Cursor loops(faces.data);
    for (std::int64_t entry = 0; entry < faces.count; entry++) {
        const glm::vec3 normal = loops.vector();
        const std::uint32_t first = loops.next<std::uint32_t>();
        if (!finite(normal)) {
            return v3d::type::fail("a face's normal is not finite");
        }
        mesh->addFace(v3d::brep::Face(normal, first));
    }

    // the blobs hold no edge numbers, so the pairs give them
    mesh->numberEdges();

    // a reference out of range would make the wireframe and the picker index past the end of
    // the mesh, so it is refused here rather than found by whatever reads it first
    return mesh->validate();
}

/**
 **/
scene::item::Item::Kind MeshCodec::kind() const noexcept {
    return scene::item::Item::Kind::Mesh;
}

/**
 **/
std::string_view MeshCodec::name() const noexcept {
    return "mesh";
}

/**
 **/
std::int64_t MeshCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
bool MeshCodec::buffered() const noexcept {
    // a row at version 1 holds its geometry's blobs
    return true;
}

/**
 **/
boost::json::object MeshCodec::payload(const scene::item::Item& item, const Records& records) const {
    boost::json::object payload;
    payload["geometry"] = records.idOf(*static_cast<const scene::item::Mesh&>(item).geometry());
    return payload;
}

/**
 **/
Decoded MeshCodec::read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const {
    if (version == 1) {
        const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>();
        return exactly(payload, {}).and_then([&]() { return decode(blobs, geometry.get()); })
            .transform([&]() -> boost::shared_ptr<scene::item::Item> { return boost::make_shared<scene::item::Mesh>(geometry); });
    }
    if (auto fields = exactly(payload, { "geometry" }); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    if (!blobs.empty()) {
        return v3d::type::fail("it has blobs its version does not define");
    }
    const boost::json::value& id = payload.at("geometry");
    const boost::shared_ptr<v3d::brep::BRep> geometry = id.is_int64() ? records.geometry(id.get_int64()) : boost::shared_ptr<v3d::brep::BRep>();
    if (!geometry) {
        return v3d::type::fail("its geometry is not one the document holds");
    }
    return boost::make_shared<scene::item::Mesh>(geometry);
}

};  // namespace v3d::editor::store
