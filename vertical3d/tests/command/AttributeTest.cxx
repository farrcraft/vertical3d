/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Operations.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/command/Attribute.h>
#include <vertical3d/src/command/Uvs.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::Mesh;

/**
 * A scene holding one selected cube.
 **/
struct Cube {
    Cube() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        cube(boost::make_shared<Mesh>(v3d::brep::cube())) {
        cube->selected(true);
        scene->add(cube);
    }

    void select(Component kind, v3d::brep::Index part) const {
        scene->components().select(cube->id(), kind, part, true);
    }

    const Attributes& attributes() const {
        return cube->geometry()->attributes();
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<Mesh> cube;
};

/**
 * An attribute operation's change, or an empty pointer when it refused or changed nothing.
 **/
boost::shared_ptr<v3d::editor::command::Attribute> changed(const v3d::editor::command::Assigned& assigned) {
    return assigned.value_or(nullptr);
}

/**
 * Why an attribute operation refused, or nothing when it did not.
 **/
std::string refusal(const v3d::editor::command::Assigned& assigned) {
    return assigned ? std::string() : assigned.error().reason;
}

/**
 * Undo and redo an attribute change, and check that each puts back the attributes from either
 * end, and keeps the parts selected.
 **/
void undoRedo(v3d::editor::command::Attribute* command, const Cube& at, const Attributes& before, std::size_t selected, Component kind) {
    const Attributes after = at.cube->geometry()->snapshot().attributes;
    command->undo();
    BOOST_CHECK(at.attributes() == before);
    BOOST_CHECK_EQUAL(at.scene->components().of(at.cube->id(), kind).size(), selected);
    command->redo();
    BOOST_CHECK(at.attributes() == after);
    BOOST_CHECK_EQUAL(at.scene->components().of(at.cube->id(), kind).size(), selected);
}

BOOST_AUTO_TEST_SUITE(attribute_command_test)

/**
 * Shade Smooth makes the selected faces smooth, and Shade Flat flat again. Undo takes each back
 * and keeps the faces selected.
 **/
BOOST_FIXTURE_TEST_CASE(shading_sets_the_selected_faces, Cube) {
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::shade(scene, false)), "no face is selected");
    select(Component::Face, 1);
    select(Component::Face, 4);

    // the faces are flat already
    const v3d::editor::command::Assigned flat = v3d::editor::command::shade(scene, true);
    BOOST_REQUIRE(flat.has_value());
    BOOST_CHECK(!*flat);

    const Attributes before = attributes();
    const boost::shared_ptr<v3d::editor::command::Attribute> smooth = changed(v3d::editor::command::shade(scene, false));
    BOOST_REQUIRE(smooth);
    BOOST_CHECK_EQUAL(smooth->name(), "shade smooth");
    const std::vector<bool>& flags = *attributes().values<bool>(Attributes::FLAT);
    for (v3d::brep::Index face = 0; face < cube->geometry()->faceCount(); face++) {
        BOOST_CHECK_EQUAL(flags[face], face != 1 && face != 4);
    }
    undoRedo(smooth.get(), *this, before, 2U, Component::Face);

    const boost::shared_ptr<v3d::editor::command::Attribute> back = changed(v3d::editor::command::shade(scene, true));
    BOOST_REQUIRE(back);
    BOOST_CHECK_EQUAL(back->name(), "shade flat");
    BOOST_CHECK(attributes().values<bool>(Attributes::FLAT)->at(1));
}

/**
 * Mark Sharp makes each selected edge sharp once, whichever half of it is selected.
 **/
BOOST_FIXTURE_TEST_CASE(sharpening_sets_the_selected_edges, Cube) {
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::sharpen(scene, true)), "no edge is selected");
    const v3d::brep::BRep& mesh = *cube->geometry();
    const v3d::brep::Index half = 0;
    select(Component::Edge, half);
    select(Component::Edge, mesh.edge(half)->pair());
    const std::vector<v3d::brep::Index> parts = v3d::editor::command::attributeParts(*scene, *cube, Component::Edge);
    BOOST_REQUIRE_EQUAL(parts.size(), 1U);
    BOOST_CHECK_EQUAL(parts.front(), mesh.edge(half)->fullEdge());

    const Attributes before = attributes();
    const boost::shared_ptr<v3d::editor::command::Attribute> sharp = changed(v3d::editor::command::sharpen(scene, true));
    BOOST_REQUIRE(sharp);
    BOOST_CHECK_EQUAL(sharp->name(), "mark sharp");
    const std::vector<bool>& flags = *attributes().values<bool>(Attributes::SHARP);
    for (v3d::brep::Index edge = 0; edge < mesh.fullEdgeCount(); edge++) {
        BOOST_CHECK_EQUAL(flags[edge], edge == parts.front());
    }
    undoRedo(sharp.get(), *this, before, 2U, Component::Edge);
    const boost::shared_ptr<v3d::editor::command::Attribute> cleared = changed(v3d::editor::command::sharpen(scene, false));
    BOOST_REQUIRE(cleared);
    BOOST_CHECK_EQUAL(cleared->name(), "clear sharp");
    BOOST_CHECK(!attributes().values<bool>(Attributes::SHARP)->at(parts.front()));
}

/**
 * A crease is set on the selected edges or vertices, by the kind asked for, and a crease of 0 is
 * a clear.
 **/
BOOST_FIXTURE_TEST_CASE(a_crease_sets_edges_or_vertices, Cube) {
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::crease(scene, Component::Face, 1.0F)), "a crease is on edges or vertices, not faces");
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::crease(scene, Component::Vertex, 1.0F)), "no vertex is selected");
    select(Component::Vertex, 3);

    const Attributes before = attributes();
    const boost::shared_ptr<v3d::editor::command::Attribute> creased = changed(v3d::editor::command::crease(scene, Component::Vertex, 4.0F));
    BOOST_REQUIRE(creased);
    BOOST_CHECK_EQUAL(creased->name(), "crease");
    BOOST_CHECK_EQUAL(attributes().values<float>(Attributes::POINT_CREASE)->at(3), 4.0F);
    BOOST_CHECK(attributes().find(Attributes::EDGE_CREASE) == nullptr);
    undoRedo(creased.get(), *this, before, 1U, Component::Vertex);

    const boost::shared_ptr<v3d::editor::command::Attribute> clear = changed(v3d::editor::command::crease(scene, Component::Vertex, 0.0F));
    BOOST_REQUIRE(clear);
    BOOST_CHECK_EQUAL(clear->name(), "clear crease");
    BOOST_CHECK_EQUAL(attributes().values<float>(Attributes::POINT_CREASE)->at(3), 0.0F);
}

/**
 * A colour paints the selected vertices or faces opaque, and a part of it below 0 is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_colour_paints_vertices_or_faces, Cube) {
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::colour(scene, Component::Edge, glm::vec3(1.0F))), "a colour is painted on vertices or faces, not edges");
    select(Component::Face, 2);
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::colour(scene, Component::Face, glm::vec3(-1.0F, 0.0F, 0.0F))), "each part of a colour is a number of 0 or more");
    BOOST_CHECK(attributes().find(Attributes::COLOR) == nullptr);

    const Attributes before = attributes();
    const boost::shared_ptr<v3d::editor::command::Attribute> painted = changed(v3d::editor::command::colour(scene, Component::Face, glm::vec3(0.0F, 0.5F, 0.0F)));
    BOOST_REQUIRE(painted);
    BOOST_CHECK_EQUAL(painted->name(), "color");
    BOOST_CHECK((v3d::brep::colorOf(*cube->geometry(), v3d::brep::Domain::Face, { 2 }) == glm::vec4(0.0F, 0.5F, 0.0F, 1.0F)));
    BOOST_CHECK((v3d::brep::colorOf(*cube->geometry(), v3d::brep::Domain::Face, { 0 }) == v3d::brep::UNPAINTED));
    undoRedo(painted.get(), *this, before, 1U, Component::Face);
}

/**
 * Project UVs lays each selected face flat in the rectangle given. Every side of the cube fills
 * the rectangle, with the cube's y axis up it on the four sides, and is not mirrored. The other
 * faces keep their coordinates.
 **/
BOOST_FIXTURE_TEST_CASE(projected_uvs_fill_the_rectangle, Cube) {
    const v3d::editor::command::UvRect rect{ .min = glm::vec2(0.25F, 0.5F), .max = glm::vec2(0.5F, 0.75F) };
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::projectUvs(scene, rect)), "no face is selected");
    const v3d::brep::BRep& mesh = *cube->geometry();
    const Attributes made = attributes();
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        BOOST_TEST_CONTEXT("face " << face) {
            scene->components().clear();
            select(Component::Face, face);
            const boost::shared_ptr<v3d::editor::command::Attribute> projected = changed(v3d::editor::command::projectUvs(scene, rect));
            BOOST_REQUIRE(projected);
            BOOST_CHECK_EQUAL(projected->name(), "project uvs");

            const std::vector<glm::vec2>& uvs = *attributes().values<glm::vec2>(Attributes::UV);
            const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, face);
            const glm::vec3 normal = v3d::brep::newellNormal(mesh, face);
            float area = 0.0F;
            for (std::size_t corner = 0; corner < loop.size(); corner++) {
                const glm::vec2 uv = uvs[loop[corner]];
                BOOST_CHECK((uv.x == rect.min.x || uv.x == rect.max.x) && (uv.y == rect.min.y || uv.y == rect.max.y));
                if (normal.y == 0.0F) {
                    BOOST_CHECK_EQUAL(uv.y == rect.max.y, mesh.vertex(mesh.edge(loop[corner])->vertex())->point().y > 0.0F);
                }
                const glm::vec2 next = uvs[loop[(corner + 1) % loop.size()]];
                area += ((uv.x * next.y) - (next.x * uv.y)) / 2.0F;
            }
            // a face's loop runs clockwise seen from outside, and so do its coordinates
            BOOST_CHECK_CLOSE(area, -0.0625F, 0.01F);
            projected->undo();
            BOOST_CHECK(attributes() == made);
        }
    }

    // the same again changes nothing
    BOOST_REQUIRE(changed(v3d::editor::command::projectUvs(scene, rect)));
    const v3d::editor::command::Assigned again = v3d::editor::command::projectUvs(scene, rect);
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK(!*again);
}

/**
 * Faces projected together share the rectangle: each half of a split face fills its half. A mesh
 * with no UVs is given them. Faces that face opposite ways, and a rectangle with no area, are
 * refused and change nothing.
 **/
BOOST_FIXTURE_TEST_CASE(faces_projected_together_share_the_rectangle, Cube) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = cube->geometry();
    mesh->attributes().remove(Attributes::UV);
    // the front's two side edges are split at their middles, and the front is split between them
    const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(*mesh, 0);
    const v3d::brep::Index first = v3d::brep::splitEdge(*mesh, loop[0]).value();
    const v3d::brep::Index second = v3d::brep::splitEdge(*mesh, loop[2]).value();
    const v3d::brep::Index half = v3d::brep::splitFace(*mesh, 0, first, second).value();
    select(Component::Face, 0);
    select(Component::Face, half);
    BOOST_REQUIRE(changed(v3d::editor::command::projectUvs(scene, {})));
    const std::vector<glm::vec2>& uvs = *attributes().values<glm::vec2>(Attributes::UV);
    for (const v3d::brep::Index face : { v3d::brep::Index{ 0 }, half }) {
        for (const v3d::brep::Index corner : v3d::brep::faceLoop(*mesh, face)) {
            // the front faces -z, so x runs left across it
            const glm::vec3 point = mesh->vertex(mesh->edge(corner)->vertex())->point();
            BOOST_CHECK_SMALL(glm::length(uvs[corner] - glm::vec2(0.5F - point.x, point.y + 0.5F)), 1.0e-6F);
        }
    }
    BOOST_CHECK(uvs[v3d::brep::faceLoop(*mesh, 1).front()] == glm::vec2(0.0F));

    const Attributes before = attributes();
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::projectUvs(scene, { .min = glm::vec2(0.5F), .max = glm::vec2(0.5F, 1.0F) })),
        "the rectangle's max is above and to the right of its min");
    scene->components().clear();
    select(Component::Face, 1);
    select(Component::Face, 3);
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::projectUvs(scene, {})), "the faces have no one side to be seen from");
    BOOST_CHECK(attributes() == before);
}

/**
 * Two items that show one mesh change it once, and a mesh that refuses puts back the meshes
 * changed before it.
 **/
BOOST_FIXTURE_TEST_CASE(meshes_change_together_or_not_at_all, Cube) {
    const boost::shared_ptr<Mesh> twin = boost::make_shared<Mesh>(cube->geometry());
    twin->selected(true);
    scene->add(twin);
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(v3d::brep::cube());
    other->selected(true);
    scene->add(other);
    BOOST_REQUIRE(other->geometry()->attributes().add(Attributes::EDGE_CREASE, v3d::brep::Domain::Point, v3d::brep::Type::Float,
        other->geometry()->vertexCount()).has_value());
    select(Component::Edge, 0);
    scene->components().select(twin->id(), Component::Edge, 2, true);
    scene->components().select(other->id(), Component::Edge, 0, true);

    const Attributes before = attributes();
    BOOST_CHECK_EQUAL(refusal(v3d::editor::command::crease(scene, Component::Edge, 2.0F)), "the mesh's crease attribute is of another domain or type");
    BOOST_CHECK(attributes() == before);

    // with the refusing mesh deselected, the shared mesh takes the first item's selection
    other->selected(false);
    const boost::shared_ptr<v3d::editor::command::Attribute> creased = changed(v3d::editor::command::crease(scene, Component::Edge, 2.0F));
    BOOST_REQUIRE(creased);
    const std::vector<float>& creases = *attributes().values<float>(Attributes::EDGE_CREASE);
    const v3d::brep::Index edge = cube->geometry()->edge(0)->fullEdge();
    for (v3d::brep::Index each = 0; each < cube->geometry()->fullEdgeCount(); each++) {
        BOOST_CHECK_EQUAL(creases[each], each == edge ? 2.0F : 0.0F);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
