/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Imported;
using v3d::interchange::mesh::Attribute;
using v3d::interchange::mesh::Crease;
using v3d::interchange::mesh::Domain;
using v3d::interchange::mesh::PointCrease;
using v3d::interchange::Mesh;
using v3d::interchange::Read;

const float TOLERANCE = 0.0001F;

Imported readFile(const std::string& path) {
    const Read read = v3d::interchange::usd::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

/**
 * The mesh of a scene with a name, which the test requires to be there.
 **/
Mesh meshNamed(const Imported& imported, const std::string& name) {
    const auto found = std::ranges::find(imported.scene.meshes, name, &Mesh::name);
    BOOST_REQUIRE_MESSAGE(found != imported.scene.meshes.end(), "no mesh is named " + name);
    return *found;
}

template <typename T>
bool close(const std::vector<T>& actual, const std::vector<T>& expected) {
    if (actual.size() != expected.size()) {
        return false;
    }
    for (std::size_t index = 0; index < actual.size(); index++) {
        if (glm::distance(actual[index], expected[index]) > TOLERANCE) {
            return false;
        }
    }
    return true;
}

bool hasNote(const Imported& imported, const std::string& text) {
    return std::ranges::any_of(imported.notes, [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

/**
 * The outward normal of a face, from its first three points.
 **/
glm::vec3 faceNormal(const Mesh& mesh, std::size_t first) {
    const glm::vec3& origin = mesh.points[mesh.indices[first]];
    return glm::normalize(glm::cross(mesh.points[mesh.indices[first + 1]] - origin, mesh.points[mesh.indices[first + 2]] - origin));
}

/**
 * Blender writes normals, both UV sets and the colour on the corners. The top face is flat
 * behind its sharp edges, and every other corner leans. Each face is painted its outward axis
 * made positive.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_what_blender_writes_on_the_corners_test) {
    const Imported imported = readFile("data/attributes.usda");
    const Mesh mesh = meshNamed(imported, "BlockMesh");

    BOOST_CHECK(imported.notes.empty());
    BOOST_REQUIRE(mesh.normals);
    const auto& normals = *mesh.normals;
    BOOST_CHECK(normals.domain == Domain::Corner);
    BOOST_REQUIRE_EQUAL(normals.values.size(), mesh.indices.size());
    std::size_t up = 0;
    for (const glm::vec3& normal : normals.values) {
        if (glm::distance(normal, glm::vec3(0.0F, 0.0F, 1.0F)) < TOLERANCE) {
            up++;
        } else {
            BOOST_CHECK_LT(std::max({ std::abs(normal.x), std::abs(normal.y), std::abs(normal.z) }), 0.99F);
        }
    }
    BOOST_CHECK_EQUAL(up, 4U);

    BOOST_REQUIRE_EQUAL(mesh.uvs.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.uvs[0].name, "st");
    BOOST_CHECK_EQUAL(mesh.uvs[1].name, "Detail");
    for (const auto& uv : mesh.uvs) {
        BOOST_CHECK(uv.domain == Domain::Corner);
        BOOST_REQUIRE_EQUAL(uv.values.size(), mesh.indices.size());
    }
    for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
        BOOST_CHECK_SMALL(glm::distance(mesh.uvs[1].values[corner], mesh.uvs[0].values[corner] * 0.5F), TOLERANCE);
    }

    BOOST_REQUIRE_EQUAL(mesh.colors.size(), 1U);
    BOOST_CHECK_EQUAL(mesh.colors[0].name, "Paint");
    BOOST_REQUIRE_EQUAL(mesh.colors[0].values.size(), mesh.indices.size());
    std::size_t first = 0;
    for (const std::uint32_t count : mesh.counts) {
        const glm::vec3 normal = faceNormal(mesh, first);
        const glm::vec4 painted(std::abs(normal.x), std::abs(normal.y), std::abs(normal.z), 1.0F);
        for (std::size_t corner = first; corner < first + count; corner++) {
            BOOST_CHECK_SMALL(glm::distance(mesh.colors[0].values[corner], painted), TOLERANCE);
        }
        first += count;
    }
}

/**
 * Blender writes a crease of c as a sharpness of 10 c squared: 0.5 round the bottom is 2.5, and
 * the corner's 1 is 10.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_the_creases_blender_writes_test) {
    const Imported imported = readFile("data/attributes.usda");
    const Mesh mesh = meshNamed(imported, "BlockMesh");

    BOOST_REQUIRE_EQUAL(mesh.creases.size(), 4U);
    for (const Crease& crease : mesh.creases) {
        BOOST_CHECK_CLOSE(crease.sharpness, 2.5F, 0.01F);
        BOOST_CHECK_CLOSE(mesh.points[crease.from].z, -0.5F, 0.01F);
        BOOST_CHECK_CLOSE(mesh.points[crease.to].z, -0.5F, 0.01F);
    }
    BOOST_REQUIRE_EQUAL(mesh.pointCreases.size(), 1U);
    BOOST_CHECK_SMALL(glm::distance(mesh.points[mesh.pointCreases[0].point], glm::vec3(-0.5F)), TOLERANCE);
    BOOST_CHECK_CLOSE(mesh.pointCreases[0].sharpness, 10.0F, 0.01F);
}

/**
 * Each interpolation is read onto its domain, and an indexed primvar is read with its indices
 * applied. The normals primvar wins over the normals attribute. st and displayColor come first,
 * though the stage gives the primvars by name. A left handed face is turned round, and the
 * values of its corners with it. A crease takes a sharpness for each edge, the one too sharp
 * clamped to 10, and a corner at a point the mesh does not have is left out with a note.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_primvars_at_every_interpolation_test) {
    const Imported imported = readFile("data/primvars.usda");
    const Mesh mesh = meshNamed(imported, "Turned");

    BOOST_CHECK(mesh.indices == std::vector<std::uint32_t>({ 2, 1, 0, 3, 2, 0 }));
    BOOST_REQUIRE(mesh.normals);
    const auto& normals = *mesh.normals;
    BOOST_CHECK(normals.domain == Domain::Face);
    BOOST_CHECK(close(normals.values, { glm::vec3(0.0F, 0.0F, -1.0F), glm::vec3(0.0F, 0.6F, -0.8F) }));

    BOOST_REQUIRE_EQUAL(mesh.uvs.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.uvs[0].name, "st");
    BOOST_CHECK(mesh.uvs[0].domain == Domain::Corner);
    BOOST_CHECK(close(mesh.uvs[0].values, { glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 0.0F), glm::vec2(0.0F, 1.0F),
                                              glm::vec2(1.0F, 1.0F), glm::vec2(0.0F, 0.0F) }));
    BOOST_CHECK_EQUAL(mesh.uvs[1].name, "alpha");
    BOOST_CHECK(mesh.uvs[1].domain == Domain::Point);
    BOOST_CHECK(close(mesh.uvs[1].values, { glm::vec2(0.0F, 0.0F), glm::vec2(0.5F, 0.0F), glm::vec2(0.5F, 0.5F), glm::vec2(0.0F, 0.5F) }));

    BOOST_REQUIRE_EQUAL(mesh.colors.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.colors[0].name, "displayColor");
    BOOST_CHECK(mesh.colors[0].domain == Domain::Mesh);
    BOOST_CHECK(close(mesh.colors[0].values, { glm::vec4(0.5F, 0.25F, 1.0F, 1.0F) }));
    BOOST_CHECK_EQUAL(mesh.colors[1].name, "Wash");
    BOOST_CHECK(mesh.colors[1].domain == Domain::Face);
    BOOST_CHECK(close(mesh.colors[1].values, { glm::vec4(1.0F, 0.0F, 0.0F, 0.5F), glm::vec4(0.0F, 1.0F, 0.0F, 0.25F) }));

    BOOST_CHECK(mesh.creases ==
        std::vector<Crease>({ { .from = 0, .to = 1, .sharpness = 1.0F }, { .from = 1, .to = 2, .sharpness = 10.0F }, { .from = 2, .to = 3, .sharpness = 3.0F } }));
    BOOST_CHECK(mesh.pointCreases == std::vector<PointCrease>({ { .point = 3, .sharpness = 4.0F } }));
    BOOST_CHECK(hasNote(imported, "mesh Turned has corners at points it does not have"));
}

/**
 * A mesh that names no subdivision scheme is subdivided, and is read as its polygons with a
 * note, as are its holes. A primitive of floats is read among its others. One of the wrong count
 * and one of two values a part are left out with a note. One sharpness serves every edge of its
 * crease.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_what_it_leaves_out_of_a_mesh_test) {
    const Imported imported = readFile("data/primvars.usda");
    const Mesh mesh = meshNamed(imported, "Rough");

    BOOST_CHECK(!mesh.normals);
    BOOST_CHECK(mesh.uvs.empty());
    BOOST_CHECK(mesh.colors.empty());
    BOOST_CHECK(mesh.creases == std::vector<Crease>({ { .from = 0, .to = 1, .sharpness = 2.0F }, { .from = 1, .to = 2, .sharpness = 2.0F } }));
    BOOST_REQUIRE_EQUAL(mesh.others.size(), 1U);
    const auto& weight = std::get<Attribute<float>>(mesh.others.front());
    BOOST_CHECK_EQUAL(weight.name, "weight");
    BOOST_CHECK(weight.values == std::vector<float>({ 1.0F, 2.0F, 3.0F, 4.0F }));
    BOOST_CHECK_EQUAL(imported.notes.size(), 5U);
    BOOST_CHECK(hasNote(imported, "mesh Rough is subdivided by catmullClark, and is read as its polygons"));
    BOOST_CHECK(hasNote(imported, "mesh Rough has holes, which are read as faces"));
    BOOST_CHECK(hasNote(imported, "mesh Rough has st whose values do not match its vertex parts"));
    BOOST_CHECK(hasNote(imported, "mesh Rough has primvar pair with several values for each part"));
}

};  // namespace
