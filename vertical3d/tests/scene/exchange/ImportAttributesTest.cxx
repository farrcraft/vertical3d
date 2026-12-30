/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Domain;
using v3d::brep::Index;

const float TOLERANCE = 0.0001F;

/**
 * A fixture of the interchange suite, read by the reader its extension names.
 **/
v3d::interchange::Imported readFixture(const std::string& name) {
    const std::string path = (boost::filesystem::path(V3D_INTERCHANGE_DATA) / name).string();
    const v3d::interchange::Read read = name.ends_with(".usda") ? v3d::interchange::usd::read(path, {}) : v3d::interchange::gltf::read(path, {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

/**
 * A file's mesh of a name, which the case requires to be there.
 **/
v3d::interchange::Mesh fileMesh(const v3d::interchange::Imported& read, const std::string& name) {
    const auto found = std::ranges::find(read.scene.meshes, name, &v3d::interchange::Mesh::name);
    BOOST_REQUIRE_MESSAGE(found != read.scene.meshes.end(), "the file has no mesh " + name);
    return *found;
}

/**
 * The geometry of the first mesh item an import made.
 **/
boost::shared_ptr<BRep> firstMesh(const v3d::editor::scene::exchange::Import& imported) {
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : imported.items) {
        if (item->kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
            return v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(item)->geometry();
        }
    }
    BOOST_FAIL("the import made no mesh");
    return {};
}

/**
 * Match each corner of one built face to the file's corner at the same point, in each file face
 * whose points are all points of the built face.
 **/
void matchFace(const v3d::interchange::Mesh& file, const BRep& mesh, Index face, std::vector<std::size_t>* found) {
    const std::vector<Index> loop = v3d::brep::faceLoop(mesh, face);
    std::vector<glm::vec3> outline;
    outline.reserve(loop.size());
    for (const Index edge : loop) {
        outline.push_back(mesh.vertex(mesh.edge(edge)->vertex())->point());
    }
    std::size_t first = 0;
    for (const std::uint32_t count : file.counts) {
        const auto begin = file.indices.begin() + static_cast<std::ptrdiff_t>(first);
        const auto end = begin + static_cast<std::ptrdiff_t>(count);
        const bool within = std::all_of(begin, end, [&](std::uint32_t point) {
            return std::find(outline.begin(), outline.end(), file.points[point]) != outline.end();
        });
        for (std::size_t corner = first; within && corner < first + count; corner++) {
            const auto at = std::find(outline.begin(), outline.end(), file.points[file.indices[corner]]);
            (*found)[loop[static_cast<std::size_t>(at - outline.begin())]] = corner;
        }
        first += count;
    }
}

/**
 * Which of a file's corners each corner of a built mesh was read from: the corner at the same
 * point of a file face whose points are all points of the built corner's face. Faces joined from
 * two triangles hold the same values at the points they share, so either serves.
 **/
std::vector<std::size_t> fileCorners(const v3d::interchange::Mesh& file, const BRep& mesh) {
    std::vector<std::size_t> found(mesh.edgeCount(), file.indices.size());
    for (Index face = 0; face < mesh.faceCount(); face++) {
        matchFace(file, mesh, face, &found);
    }
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        BOOST_REQUIRE_MESSAGE(found[edge] < file.indices.size(), "corner " + std::to_string(edge) + " is no corner of the file's");
    }
    return found;
}

/**
 * An attribute's value at one of a file's corners, read on its domain.
 **/
template <typename T>
T fileValue(const v3d::interchange::Mesh& file, const v3d::interchange::mesh::Attribute<T>& attribute, std::size_t corner) {
    switch (attribute.domain) {
        case v3d::interchange::mesh::Domain::Mesh:
            return attribute.values.front();
        case v3d::interchange::mesh::Domain::Face: {
            std::size_t first = 0;
            for (std::size_t face = 0; face < file.counts.size(); face++) {
                if (corner < first + file.counts[face]) {
                    return attribute.values[face];
                }
                first += file.counts[face];
            }
            break;
        }
        case v3d::interchange::mesh::Domain::Point:
            return attribute.values[file.indices[corner]];
        case v3d::interchange::mesh::Domain::Corner:
            return attribute.values[corner];
    }
    return T{};
}

/**
 * A built mesh's value of an attribute at a corner, read from the corner or its point.
 **/
template <typename T>
T meshValue(const BRep& mesh, const std::string& name, Index corner) {
    const v3d::brep::Layer* layer = mesh.attributes().find(name);
    const std::vector<T>* values = mesh.attributes().values<T>(name);
    BOOST_REQUIRE_MESSAGE(layer != nullptr && values != nullptr, "the mesh has no attribute " + name);
    return layer->domain == Domain::Point ? (*values)[mesh.edge(corner)->vertex()] : (*values)[corner];
}

/**
 * Check that every corner of a built mesh is lit by the file's normal for it, and holds each of
 * the file's UV sets and colours, the first of each under the mesh's own name.
 **/
void keepsEveryValue(const v3d::interchange::Mesh& file, const BRep& mesh) {
    const std::vector<std::size_t> from = fileCorners(file, mesh);
    const std::vector<glm::vec3> lit = v3d::brep::cornerNormals(mesh);
    BOOST_REQUIRE(file.normals);
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        const glm::vec3 wanted = glm::normalize(fileValue(file, *file.normals, from[corner]));
        BOOST_CHECK_MESSAGE(glm::distance(lit[corner], wanted) < 0.02F, "corner " + std::to_string(corner) + " is lit another way");
        for (std::size_t layer = 0; layer < file.uvs.size(); layer++) {
            const std::string name = layer == 0 ? std::string(Attributes::UV) : file.uvs[layer].name;
            BOOST_CHECK_SMALL(glm::distance(meshValue<glm::vec2>(mesh, name, corner), fileValue(file, file.uvs[layer], from[corner])), TOLERANCE);
        }
        for (std::size_t layer = 0; layer < file.colors.size(); layer++) {
            const std::string name = layer == 0 ? std::string(Attributes::COLOR) : file.colors[layer].name;
            BOOST_CHECK_SMALL(glm::distance(meshValue<glm::vec4>(mesh, name, corner), fileValue(file, file.colors[layer], from[corner])), TOLERANCE);
        }
    }
}

/**
 * Whether each face of a mesh is flat where it faces one way, and smooth otherwise.
 **/
void flatWhereFacing(const BRep& mesh, const glm::vec3& facing) {
    const std::vector<bool>* flat = mesh.attributes().values<bool>(Attributes::FLAT);
    BOOST_REQUIRE(flat != nullptr);
    for (Index face = 0; face < mesh.faceCount(); face++) {
        BOOST_CHECK_EQUAL((*flat)[face], glm::dot(mesh.face(face)->normal(), facing) > 0.99F);
    }
}

BOOST_AUTO_TEST_SUITE(import_attributes_test)

/**
 * Blender's cube comes back as six quads whose corners hold what the file gave them. The top,
 * behind its sharp edges, is flat, and every other face smooth, which the flags alone derive.
 **/
BOOST_AUTO_TEST_CASE(a_gltf_mesh_keeps_its_attributes) {
    const v3d::interchange::Imported read = readFixture("attributes.glb");
    const v3d::editor::scene::exchange::Import imported = v3d::editor::scene::exchange::importScene(read.scene, { .rate = 24.0F, .metres = 1.0 });
    BOOST_CHECK(imported.notes.empty());
    const boost::shared_ptr<BRep> mesh = firstMesh(imported);
    BOOST_CHECK_EQUAL(mesh->faceCount(), 6U);
    BOOST_CHECK(mesh->validateStrict().has_value());
    keepsEveryValue(fileMesh(read, "BlockMesh"), *mesh);
    // Blender's top is glTF's +y
    flatWhereFacing(*mesh, glm::vec3(0.0F, 1.0F, 0.0F));
    BOOST_CHECK(mesh->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    BOOST_CHECK(mesh->attributes().find("TEXCOORD_1") != nullptr);
    BOOST_CHECK(mesh->attributes().find(Attributes::COLOR)->domain == Domain::Corner);
}

/**
 * The same cube written as USD keeps the same values, and its creases too: Blender writes the
 * bottom edges' crease of 0.5 as 2.5 and the corner's crease of 1 as 10.
 **/
BOOST_AUTO_TEST_CASE(a_usd_mesh_keeps_its_attributes_and_creases) {
    const v3d::interchange::Imported read = readFixture("attributes.usda");
    const v3d::editor::scene::exchange::Import imported = v3d::editor::scene::exchange::importScene(read.scene, { .rate = 24.0F, .metres = 1.0 });
    BOOST_CHECK(imported.notes.empty());
    const boost::shared_ptr<BRep> mesh = firstMesh(imported);
    keepsEveryValue(fileMesh(read, "BlockMesh"), *mesh);
    // the mesh is in Blender's own axes, z up
    flatWhereFacing(*mesh, glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_CHECK(mesh->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    BOOST_CHECK(mesh->attributes().find("Detail") != nullptr);

    const std::vector<float>* edges = mesh->attributes().values<float>(Attributes::EDGE_CREASE);
    const std::vector<float>* points = mesh->attributes().values<float>(Attributes::POINT_CREASE);
    BOOST_REQUIRE(edges != nullptr && points != nullptr);
    for (Index edge = 0; edge < mesh->edgeCount(); edge++) {
        // the half edge after this one runs from its end to the next one's
        const v3d::brep::HalfEdge* next = mesh->edge(mesh->edge(edge)->next());
        const float high = std::max(mesh->vertex(mesh->edge(edge)->vertex())->point().z, mesh->vertex(next->vertex())->point().z);
        BOOST_CHECK_SMALL((*edges)[next->fullEdge()] - (high < 0.0F ? 2.5F : 0.0F), TOLERANCE);
    }
    for (Index vertex = 0; vertex < mesh->vertexCount(); vertex++) {
        const bool corner = mesh->vertex(vertex)->point() == glm::vec3(-0.5F);
        BOOST_CHECK_SMALL((*points)[vertex] - (corner ? 10.0F : 0.0F), TOLERANCE);
    }
}

/**
 * A left handed stage's square keeps its values on the right corners once its faces are turned.
 * The first triangle's normal is its own, so it is flat, and the second's leans, which only a
 * custom normal holds. A colour for the whole mesh is on its points, and one for each face on
 * the corners.
 **/
BOOST_AUTO_TEST_CASE(a_left_handed_mesh_keeps_its_values_and_a_custom_normal) {
    const v3d::interchange::Imported read = readFixture("primvars.usda");
    const v3d::interchange::Mesh file = fileMesh(read, "Turned");
    v3d::interchange::Scene scene;
    scene.meshes.push_back(file);
    scene.nodes.emplace_back();
    scene.nodes.back().mesh = 0;
    const v3d::editor::scene::exchange::Import imported = v3d::editor::scene::exchange::importScene(scene, { .rate = 24.0F, .metres = 1.0 });
    const boost::shared_ptr<BRep> mesh = firstMesh(imported);
    BOOST_REQUIRE_EQUAL(mesh->faceCount(), 2U);
    keepsEveryValue(file, *mesh);

    const std::vector<bool>& flat = *mesh->attributes().values<bool>(Attributes::FLAT);
    BOOST_CHECK(flat[0] != flat[1]);
    BOOST_CHECK(mesh->attributes().find(Attributes::CUSTOM_NORMAL) != nullptr);
    BOOST_CHECK(mesh->attributes().find(Attributes::COLOR)->domain == Domain::Point);
    BOOST_CHECK(mesh->attributes().find("Wash")->domain == Domain::Corner);
    BOOST_CHECK(mesh->attributes().find("alpha") != nullptr);

    // each crease is on the edge between its points, and a crease at a point the mesh does not
    // have is noted
    const std::vector<float>& edges = *mesh->attributes().values<float>(Attributes::EDGE_CREASE);
    for (const v3d::interchange::mesh::Crease& crease : file.creases) {
        const glm::vec3 one = file.points[crease.from];
        const glm::vec3 other = file.points[crease.to];
        bool seen = false;
        for (Index edge = 0; edge < mesh->edgeCount(); edge++) {
            // the half edge after this one runs from its end to the next one's
            const v3d::brep::HalfEdge* next = mesh->edge(mesh->edge(edge)->next());
            const glm::vec3 start = mesh->vertex(mesh->edge(edge)->vertex())->point();
            const glm::vec3 end = mesh->vertex(next->vertex())->point();
            if ((start == one && end == other) || (start == other && end == one)) {
                BOOST_CHECK_SMALL(edges[next->fullEdge()] - crease.sharpness, TOLERANCE);
                seen = true;
            }
        }
        BOOST_CHECK(seen);
    }
    const bool lost = std::ranges::any_of(file.pointCreases, [&file](const v3d::interchange::mesh::PointCrease& crease) { return crease.point >= file.points.size(); });
    BOOST_CHECK_EQUAL(std::ranges::any_of(imported.notes, [](const std::string& note) { return note.find("creases") != std::string::npos; }), lost);
}

/**
 * A colour a file gives each point stays on the points.
 **/
BOOST_AUTO_TEST_CASE(a_colour_on_points_stays_on_points) {
    const v3d::interchange::Imported read = readFixture("uneven.gltf");
    v3d::interchange::Scene scene;
    scene.meshes.push_back(fileMesh(read, "Lone"));
    scene.nodes.emplace_back();
    scene.nodes.back().mesh = 0;
    const v3d::editor::scene::exchange::Import imported = v3d::editor::scene::exchange::importScene(scene, { .rate = 24.0F, .metres = 1.0 });
    const boost::shared_ptr<BRep> mesh = firstMesh(imported);
    const v3d::brep::Layer* colour = mesh->attributes().find(Attributes::COLOR);
    BOOST_REQUIRE(colour != nullptr);
    BOOST_CHECK(colour->domain == Domain::Point);
    BOOST_CHECK_EQUAL(colour->size(), mesh->vertexCount());
    // with no normals, the triangle is flat
    BOOST_CHECK(mesh->attributes().find(Attributes::FLAT) == nullptr);
}

/**
 * A UV set of the wrong count is left out with a note, and the build goes on without it.
 **/
BOOST_AUTO_TEST_CASE(an_attribute_that_does_not_fit_is_noted) {
    v3d::interchange::Scene scene;
    v3d::interchange::Mesh square;
    square.name = "square";
    square.points = { glm::vec3(0, 0, 0), glm::vec3(1, 0, 0), glm::vec3(1, 1, 0), glm::vec3(0, 1, 0) };
    square.counts = { 4 };
    square.indices = { 0, 1, 2, 3 };
    square.uvs.push_back({ .name = "st", .domain = v3d::interchange::mesh::Domain::Point, .values = { glm::vec2(0.0F) } });
    square.colors.push_back({ .name = "tint", .domain = v3d::interchange::mesh::Domain::Face, .values = { glm::vec4(1.0F) } });
    square.colors.push_back({ .name = "color", .domain = v3d::interchange::mesh::Domain::Face, .values = { glm::vec4(0.5F) } });
    scene.meshes.push_back(square);
    scene.nodes.emplace_back();
    scene.nodes.back().mesh = 0;
    const v3d::editor::scene::exchange::Import imported = v3d::editor::scene::exchange::importScene(scene, { .rate = 24.0F, .metres = 1.0 });
    const boost::shared_ptr<BRep> mesh = firstMesh(imported);
    BOOST_CHECK(mesh->attributes().find(Attributes::UV) == nullptr);
    BOOST_CHECK(mesh->attributes().find(Attributes::COLOR) != nullptr);
    BOOST_REQUIRE_EQUAL(imported.notes.size(), 2U);
    BOOST_CHECK_NE(imported.notes[0].find("attribute st of mesh square does not hold one value"), std::string::npos);
    BOOST_CHECK_NE(imported.notes[1].find("attribute color of mesh square has a name another"), std::string::npos);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
