/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/scene/deform/wrap/Fitting.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace wrap = v3d::editor::scene::deform::wrap;
using v3d::editor::command::Deform;
using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::deform::PerPoint;
using v3d::editor::scene::deform::pointsOf;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Interpolation;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::scene::item::Mesh;

/**
 * A unit cube, a coat round it that is a cube half as large again, and a lattice of two points
 * along each axis that the inner cube bends by.
 **/
struct Bench {
    explicit Bench(float size = 1.5F) {
        for (v3d::brep::Index each = 0; each < coat->geometry()->vertexCount(); each++) {
            v3d::brep::Vertex* const vertex = coat->geometry()->vertex(each);
            vertex->point(vertex->point() * size);
        }
        coat->geometry()->touch();
        coat->name("Coat");
        body->name("Body");
        v3d::editor::test::deformable(scene.get());
        scene->add(coat);
        scene->add(body);
        scene->add(lattice);
        lattice->cage(Cage({ 2, 2, 2 }, Interpolation::Trilinear));
        Stack stack;
        stack.add({ .id = 100, .name = "Lattice", .kind = scene->kinds().named("lattice"), .item = lattice->documentId() });
        BOOST_REQUIRE(scene->deformers(body->id(), stack));
        scene->nextDocumentId(200);
    }

    /** Bind the coat to the body as both stand. **/
    void bind() const {
        const Deform::Made made = Deform::bind({ .scene = scene, .mesh = coat }, body);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    void pull(std::size_t point, const glm::vec3& offset) const {
        Cage cage = lattice->cage();
        cage.offset(point, offset);
        lattice->cage(cage);
    }

    const Deformer& last() const {
        return coat->deformers().deformers().back();
    }

    PerPoint held() const {
        return pointsOf(*coat->geometry());
    }

    PerPoint shown(const boost::shared_ptr<Mesh>& mesh) const {
        return pointsOf(*scene->evaluate().shape(*mesh).geometry);
    }

    PerPoint shown() const {
        return shown(coat);
    }

    /** Where the coat's points show in the world. **/
    PerPoint world() const {
        PerPoint made = shown();
        for (glm::vec3& point : made) {
            point = glm::vec3(scene->evaluate().placed(coat->id()).world * glm::vec4(point, 1.0F));
        }
        return made;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    boost::shared_ptr<Mesh> coat = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Mesh> body = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
};

/** How far apart the points of two shapes are, at most. **/
float apart(const PerPoint& first, const PerPoint& second) {
    BOOST_REQUIRE_EQUAL(first.size(), second.size());
    float most = 0.0F;
    for (std::size_t each = 0; each < first.size(); each++) {
        most = std::max(most, glm::length(first[each] - second[each]));
    }
    return most;
}

/** The points of a shape after a matrix. **/
PerPoint after(const glm::mat4& matrix, PerPoint points) {
    for (glm::vec3& point : points) {
        point = glm::vec3(matrix * glm::vec4(point, 1.0F));
    }
    return points;
}

BOOST_AUTO_TEST_SUITE(deform_wrap_test)

/**
 * A wrap changes nothing where it is bound, however the two meshes are placed and whatever bends
 * the surface.
 **/
BOOST_FIXTURE_TEST_CASE(a_bind_moves_nothing, Bench) {
    pull(7, glm::vec3(0.5F, 0.25F, -0.5F));
    body->placement({ .position = { 0.1F, 0.7F, 0.3F }, .rotation = glm::normalize(glm::quat(0.7F, 0.1F, 0.5F, 0.3F)), .scale = { 3.0F, 1.7F, 2.3F } });
    coat->placement({ .position = { 0.2F, 0.1F, 0.4F }, .rotation = glm::normalize(glm::quat(0.3F, 0.9F, 0.5F, 0.3F)), .scale = { 0.7F, 1.1F, 0.9F } });
    bind();
    BOOST_CHECK(shown() == held());
    BOOST_CHECK(wrap::fitting(*scene, *coat, last()).has_value());
}

/**
 * A mesh that lies on the surface shows as the surface does when a lattice bends it.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_on_the_surface_bends_as_it_does) {
    const Bench bench(1.0F);
    bench.bind();
    bench.pull(7, glm::vec3(0.5F, 0.25F, -0.5F));
    bench.pull(2, glm::vec3(0.0F, 0.4F, 0.1F));
    BOOST_CHECK_GT(apart(bench.shown(), bench.held()), 0.3F);
    BOOST_CHECK_LE(apart(bench.shown(), bench.shown(bench.body)), 1e-6F);
}

/**
 * A mesh round one that a lattice bends moves where the lattice bends it, and stays exactly as it
 * was where its place on the surface has no edge with what moved.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_round_the_surface_follows_the_bend, Bench) {
    bind();
    const PerPoint before = shown(body);
    pull(7, glm::vec3(0.3F));
    const PerPoint bent = shown(body);
    const PerPoint made = shown();
    std::size_t still = 0;
    for (std::size_t each = 0; each < made.size(); each++) {
        if (bent[each] != before[each]) {
            // the corner of the coat is that of the body, so it goes the way the body's went
            BOOST_CHECK_GT(glm::dot(made[each] - held()[each], bent[each] - before[each]), 0.05F);
        }
        still += made[each] == held()[each] ? 1U : 0U;
    }
    // these have no edge with the corner that moved
    BOOST_CHECK_EQUAL(still, 4U);
}

/**
 * A surface that is moved, turned and grown as a whole takes the mesh with it as it does itself.
 * One that is mirrored does too.
 **/
BOOST_FIXTURE_TEST_CASE(a_surface_moved_whole_carries_the_mesh, Bench) {
    bind();
    body->placement({ .position = { 1.0F, 2.0F, 3.0F }, .rotation = glm::normalize(glm::quat(0.2F, 0.9F, 0.4F, 0.3F)), .scale = glm::vec3(2.0F) });
    BOOST_CHECK_LE(apart(shown(), after(scene->evaluate().placed(body->id()).world, held())), 1e-5F);
    body->placement({ .position = { 1.0F, 0.0F, 0.0F }, .scale = { -1.0F, 1.0F, 1.0F } });
    BOOST_CHECK_LE(apart(shown(), after(scene->evaluate().placed(body->id()).world, held())), 1e-5F);
}

/**
 * Moving the mesh alone leaves its points where they are in the world, and moving what holds both
 * moves both.
 **/
BOOST_FIXTURE_TEST_CASE(the_points_stay_on_the_surface, Bench) {
    bind();
    const PerPoint before = world();
    coat->placement({ .position = { 2.0F, 0.0F, 1.0F }, .rotation = glm::normalize(glm::quat(0.3F, 0.9F, 0.5F, 0.3F)), .scale = glm::vec3(0.5F) });
    BOOST_CHECK_LE(apart(world(), before), 1e-5F);
    BOOST_CHECK_GT(apart(shown(), held()), 0.5F);

    const boost::shared_ptr<Group> group = boost::make_shared<Group>();
    scene->add(group);
    BOOST_REQUIRE(scene->parent(coat->id(), group->id()));
    BOOST_REQUIRE(scene->parent(body->id(), group->id()));
    const PerPoint alone = shown();
    group->translation(glm::vec3(4.0F, 5.0F, 6.0F));
    BOOST_CHECK_LE(apart(shown(), alone), 1e-5F);
}

/**
 * What an earlier deformer does to a point is turned with the surface and added to what the wrap
 * does. The points that are bound are the ones it gives.
 **/
BOOST_FIXTURE_TEST_CASE(an_earlier_deformer_still_acts, Bench) {
    BOOST_REQUIRE(scene->deformers(coat->id(), v3d::editor::test::offset(100, 0.0F)));
    bind();
    BOOST_CHECK_EQUAL(coat->deformers().deformers().size(), 2U);
    body->rotation(glm::angleAxis(1.5707963F, glm::vec3(0.0F, 0.0F, 1.0F)));
    Stack stack = coat->deformers();
    stack.set(Stack::path(100, "x"), 0.25F);
    BOOST_REQUIRE(scene->deformers(coat->id(), stack));
    PerPoint expected = held();
    for (glm::vec3& point : expected) {
        point.x += 0.25F;
    }
    BOOST_CHECK_LE(apart(shown(), after(scene->evaluate().placed(body->id()).world, expected)), 1e-5F);
}

/**
 * A wrap whose surface is gone, one that is not bound, and one whose mesh or surface is not
 * numbered as it was, move nothing. The last is reported.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_followed_moves_nothing, Bench) {
    bind();
    body->translation(glm::vec3(1.0F));
    const PerPoint moved = shown();
    BOOST_REQUIRE(moved != held());
    const std::int64_t id = last().id;
    const wrap::Binding bound = *last().binding;
    const auto give = [&](const boost::shared_ptr<const wrap::Binding>& binding) {
        Stack stack = coat->deformers();
        BOOST_REQUIRE(stack.bind(id, binding));
        BOOST_REQUIRE(scene->deformers(coat->id(), stack));
    };

    give(nullptr);
    BOOST_CHECK(shown() == held());
    BOOST_CHECK(wrap::fitting(*scene, *coat, last()).has_value());
    for (const bool own : { false, true }) {
        wrap::Binding other = bound;
        (own ? other.mesh : other.surface) += 1;
        give(boost::make_shared<wrap::Binding>(other));
        BOOST_CHECK(shown() == held());
        const auto fits = wrap::fitting(*scene, *coat, last());
        BOOST_REQUIRE(!fits);
        BOOST_CHECK_EQUAL(fits.error().reason, own ? "the vertices or faces of its mesh are not those it was bound with" :
            "the vertices or faces of the mesh it follows are not those it was bound to");
        BOOST_CHECK_EQUAL(wrap::unfitted(*scene, { body->geometry().get() }).size(), 1U);
        BOOST_CHECK(wrap::unfitted(*scene, {}).empty());
    }
    give(boost::make_shared<wrap::Binding>(bound));
    BOOST_CHECK(shown() == moved);

    BOOST_REQUIRE(scene->remove(body->id()));
    BOOST_CHECK(shown() == held());
}

/**
 * The numbering of a mesh does not depend on where its vertices are, and differs between meshes
 * with other faces.
 **/
BOOST_AUTO_TEST_CASE(a_numbering_is_of_the_faces_alone) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const std::uint64_t number = wrap::numberingOf(*cube);
    cube->vertex(0)->point(glm::vec3(9.0F));
    BOOST_CHECK_EQUAL(wrap::numberingOf(*cube), number);
    BOOST_CHECK_NE(wrap::numberingOf(*v3d::brep::plane()), number);
    BOOST_CHECK_NE(wrap::numberingOf(*v3d::brep::cylinder()), number);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
