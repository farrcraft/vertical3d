/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Attribute.h>
#include <api/interchange/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Domain;
using v3d::interchange::Imported;
using v3d::interchange::Mesh;
using v3d::interchange::Read;

const float TOLERANCE = 0.0001F;

Imported readFile(const std::string& path) {
    const Read read = v3d::interchange::readGltf(path);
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

bool close(const glm::vec4& actual, const glm::vec4& expected) {
    return glm::all(glm::lessThan(glm::abs(actual - expected), glm::vec4(TOLERANCE)));
}

bool hasNote(const Imported& imported, const std::string& text) {
    return std::ranges::any_of(imported.notes, [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

/**
 * Blender's exporter splits a point for each face, so every attribute is on the points. The top
 * face is flat behind its sharp edges, and every other corner leans, since the sides and the
 * bottom are smooth.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_normals_from_blender_test) {
    const Imported imported = readFile("data/attributes.glb");
    const Mesh mesh = meshNamed(imported, "BlockMesh");

    BOOST_CHECK(imported.notes.empty());
    BOOST_REQUIRE(mesh.normals);
    const auto& normals = *mesh.normals;
    BOOST_CHECK_EQUAL(normals.name, "NORMAL");
    BOOST_CHECK(normals.domain == Domain::Point);
    BOOST_REQUIRE_EQUAL(normals.values.size(), mesh.points.size());
    std::size_t up = 0;
    for (const glm::vec3& normal : normals.values) {
        BOOST_CHECK_SMALL(glm::length(normal) - 1.0F, TOLERANCE);
        // Blender's top is glTF's +y
        if (glm::distance(normal, glm::vec3(0.0F, 1.0F, 0.0F)) < TOLERANCE) {
            up++;
        } else {
            BOOST_CHECK_LT(std::max({ std::abs(normal.x), std::abs(normal.y), std::abs(normal.z) }), 0.99F);
        }
    }
    BOOST_CHECK_EQUAL(up, 4U);
    BOOST_CHECK(mesh.creases.empty());
    BOOST_CHECK(mesh.pointCreases.empty());
}

/**
 * Detail is UVMap halved, which holds only with v turned back to run up from the bottom.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_every_uv_set_with_v_turned_up_test) {
    const Imported imported = readFile("data/attributes.glb");
    const Mesh mesh = meshNamed(imported, "BlockMesh");

    BOOST_REQUIRE_EQUAL(mesh.uvs.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.uvs[0].name, "TEXCOORD_0");
    BOOST_CHECK_EQUAL(mesh.uvs[1].name, "TEXCOORD_1");
    for (const auto& uv : mesh.uvs) {
        BOOST_CHECK(uv.domain == Domain::Point);
        BOOST_REQUIRE_EQUAL(uv.values.size(), mesh.points.size());
    }
    for (std::size_t point = 0; point < mesh.points.size(); point++) {
        BOOST_CHECK_SMALL(glm::distance(mesh.uvs[1].values[point], mesh.uvs[0].values[point] * 0.5F), TOLERANCE);
    }
    // Blender's cube lays a face at (0.125, 0.75), which glTF holds as (0.125, 0.25)
    const auto at = [&mesh](const glm::vec2& wanted) {
        return std::ranges::any_of(mesh.uvs[0].values, [&wanted](const glm::vec2& uv) { return glm::distance(uv, wanted) < TOLERANCE; });
    };
    BOOST_CHECK(at(glm::vec2(0.125F, 0.75F)));
    BOOST_CHECK(!at(glm::vec2(0.125F, 0.25F)));
}

/**
 * Each face is painted its outward axis made positive, in Blender's axes, whose y and z are
 * glTF's z and y.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_a_colour_on_each_corner_test) {
    const Imported imported = readFile("data/attributes.glb");
    const Mesh mesh = meshNamed(imported, "BlockMesh");

    BOOST_REQUIRE_EQUAL(mesh.colors.size(), 1U);
    BOOST_CHECK_EQUAL(mesh.colors[0].name, "COLOR_0");
    BOOST_REQUIRE_EQUAL(mesh.colors[0].values.size(), mesh.points.size());
    for (std::size_t first = 0; first + 2 < mesh.indices.size(); first += 3) {
        const glm::vec3& origin = mesh.points[mesh.indices[first]];
        const glm::vec3 normal = glm::normalize(glm::cross(mesh.points[mesh.indices[first + 1]] - origin, mesh.points[mesh.indices[first + 2]] - origin));
        const glm::vec4 painted(std::abs(normal.x), std::abs(normal.z), std::abs(normal.y), 1.0F);
        for (std::size_t corner = first; corner < first + 3; corner++) {
            BOOST_CHECK(close(mesh.colors[0].values[mesh.indices[corner]], painted));
        }
    }
}

/**
 * An attribute one primitive has and another does not is left out with a note, as is what the
 * scene holds nothing for. Normals both primitives have are kept, and a colour of three
 * components is opaque.
 **/
BOOST_AUTO_TEST_CASE(gltf_leaves_out_what_its_primitives_do_not_share_test) {
    const Imported imported = readFile("data/uneven.gltf");
    const Mesh pair = meshNamed(imported, "Pair");
    const Mesh lone = meshNamed(imported, "Lone");

    BOOST_REQUIRE(pair.normals);
    const auto& normals = *pair.normals;
    BOOST_CHECK_EQUAL(normals.values.size(), 6U);
    BOOST_CHECK(pair.uvs.empty());
    BOOST_CHECK(pair.colors.empty());
    BOOST_CHECK(pair.others.empty());
    BOOST_CHECK_EQUAL(imported.notes.size(), 5U);
    BOOST_CHECK(hasNote(imported, "mesh Pair gives COLOR_0 to some of its points and not others"));
    BOOST_CHECK(hasNote(imported, "mesh Pair gives TEXCOORD_0 to some of its points and not others"));
    BOOST_CHECK(hasNote(imported, "mesh Pair has TANGENT, which is left out"));
    BOOST_CHECK(hasNote(imported, "mesh Pair gives _WEIGHT to some of its points and not others"));
    BOOST_CHECK(hasNote(imported, "mesh Pair has a material, which is left out"));

    BOOST_CHECK(!lone.normals);
    BOOST_REQUIRE_EQUAL(lone.colors.size(), 1U);
    const std::vector<glm::vec4>& colours = lone.colors[0].values;
    BOOST_REQUIRE_EQUAL(colours.size(), 3U);
    BOOST_CHECK(close(colours[0], glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    BOOST_CHECK(close(colours[1], glm::vec4(0.0F, 1.0F, 0.0F, 1.0F)));
    BOOST_CHECK(close(colours[2], glm::vec4(0.0F, 0.0F, 1.0F, 1.0F)));
}

};  // namespace
