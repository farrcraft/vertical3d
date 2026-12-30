/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/blend/Change.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::editor::command::blend::Change;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using Names = std::vector<std::string>;

constexpr glm::vec3 LIFT(0.0F, 0.0F, 1.0F);

/**
 * A scene with a flat mesh called Face, and a second item called Twin that shows its geometry.
 **/
struct Bench {
    Bench() {
        v3d::editor::test::deformable(scene.get());
        face->name("Face");
        twin->name("Twin");
        scene->add(face);
        scene->add(twin);
    }

    Change::Subject subject(const std::string& deformer = "") const {
        return { .scene = scene, .mesh = face, .deformer = deformer };
    }

    /** Do a change that was made, and changes something. **/
    static boost::shared_ptr<Change> done(const Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE_MESSAGE(!(*made)->empty(), (*made)->said());
        (*made)->redo();
        return *made;
    }

    static std::string refused(const Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    /** Move the first point of a mesh, as an edit does. **/
    static void lift(const Mesh& mesh, const glm::vec3& by) {
        BRep& geometry = *mesh.geometry();
        geometry.vertex(0)->point(geometry.vertex(0)->point() + by);
        geometry.touch();
    }

    /** Where a mesh item shows its points. **/
    deform::PerPoint shown(const Mesh& mesh) const {
        return deform::pointsOf(*scene->evaluate().shape(mesh).geometry);
    }

    Names targets() const {
        return deform::targetsOf(face->geometry()->attributes());
    }

    /** The deformers of a mesh, each with the target it adds. **/
    static Names stack(const Mesh& mesh) {
        Names made;
        for (const deform::Deformer& each : mesh.deformers().deformers()) {
            made.push_back(each.name + ">" + each.target);
        }
        return made;
    }

    boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    boost::shared_ptr<Mesh> face = boost::make_shared<Mesh>(v3d::brep::plane());
    boost::shared_ptr<Mesh> twin = boost::make_shared<Mesh>(face->geometry());
    deform::PerPoint rest = deform::pointsOf(*face->geometry());
};

BOOST_AUTO_TEST_SUITE(blend_command_test)

/**
 * An edit made after the shape was held becomes a target. The item looks as it did, the geometry
 * has the points and the normals it had, and the other item that shows it loses the edit. Undo puts
 * the edit back into the geometry.
 **/
BOOST_FIXTURE_TEST_CASE(an_edit_becomes_a_target_test, Bench) {
    done(Change::hold(subject()));
    const glm::vec3 normal = face->geometry()->face(0)->normal();
    // the first edit reaches every point, so the faces turn
    deform::PerPoint points = rest;
    for (glm::vec3& point : points) {
        point = glm::vec3(point.y, point.z, point.x * 2.0F);
    }
    BRep turned = *face->geometry();
    const auto moved = deform::moved(turned, points);
    for (Index point = 0; point < points.size(); point++) {
        face->geometry()->vertex(point)->point(points[point]);
    }
    face->geometry()->face(0)->normal(moved->face(0)->normal());
    face->geometry()->touch();
    BOOST_REQUIRE(face->geometry()->face(0)->normal() != normal);

    const boost::shared_ptr<Change> change = done(Change::add(subject(), "Smile"));
    BOOST_CHECK_EQUAL(change->said(), "added the blend shape target Smile to Face");
    BOOST_CHECK(targets() == Names{ "Smile" });
    BOOST_CHECK(stack(*face) == Names{ "Smile>Smile" });
    BOOST_CHECK(deform::heldShape(face->geometry()->attributes()) == nullptr);
    BOOST_CHECK(deform::pointsOf(*face->geometry()) == rest);
    BOOST_CHECK(face->geometry()->face(0)->normal() == normal);
    BOOST_CHECK(shown(*face) == points);
    BOOST_CHECK(shown(*twin) == rest);

    change->undo();
    BOOST_CHECK(targets().empty());
    BOOST_CHECK(face->deformers().empty());
    BOOST_CHECK(deform::pointsOf(*face->geometry()) == points);
    BOOST_CHECK(face->geometry()->face(0)->normal() == moved->face(0)->normal());
    BOOST_CHECK(deform::heldShape(face->geometry()->attributes()) != nullptr);
    change->redo();
    BOOST_CHECK(shown(*face) == points);
    BOOST_CHECK(deform::pointsOf(*face->geometry()) == rest);
}

/**
 * A target copied from another mesh takes the shape that mesh shows, its deformers and all, in its
 * own space. Its weight is nothing, so the item looks as it did.
 **/
BOOST_FIXTURE_TEST_CASE(another_mesh_becomes_a_target_test, Bench) {
    const boost::shared_ptr<Mesh> sculpt = boost::make_shared<Mesh>(boost::make_shared<BRep>(*face->geometry()));
    sculpt->name("Frown");
    sculpt->translation(glm::vec3(50.0F, 0.0F, 0.0F));
    scene->add(sculpt);
    lift(*sculpt, LIFT);
    BOOST_REQUIRE(scene->deformers(sculpt->id(), v3d::editor::test::offset(scene->nextDocumentId(), 3.0F)));
    scene->nextDocumentId(scene->nextDocumentId() + 1);

    done(Change::from(subject(), sculpt, ""));
    BOOST_CHECK(targets() == Names{ "Frown" });
    BOOST_CHECK(shown(*face) == rest);
    const deform::PerPoint& offsets = *deform::targetNamed(face->geometry()->attributes(), "Frown");
    BOOST_CHECK(offsets[0] == LIFT + glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK(offsets[1] == glm::vec3(3.0F, 0.0F, 0.0F));

    // a name that is taken takes a number, and so does the blend shape's
    done(Change::from(subject(), sculpt, ""));
    BOOST_CHECK(targets() == (Names{ "Frown", "Frown.001" }));
    BOOST_CHECK(stack(*face) == (Names{ "Frown>Frown", "Frown.001>Frown.001" }));

    BOOST_CHECK_EQUAL(refused(Change::from(subject(), twin, "")), "add blend shape target: Twin has the shape of Face already");
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    cube->name("Cube");
    BOOST_CHECK_EQUAL(refused(Change::from(subject(), cube, "")), "add blend shape target: the mesh to copy is one of the scene");
    scene->add(cube);
    BOOST_CHECK_EQUAL(refused(Change::from(subject(), cube, "")),
        "add blend shape target: Cube does not have the same vertices and faces as Face");
}

/**
 * A blend shape runs before the deformers that are not blend shapes, and after those that are.
 **/
BOOST_FIXTURE_TEST_CASE(a_blend_shape_runs_first_test, Bench) {
    BOOST_REQUIRE(scene->deformers(face->id(), v3d::editor::test::offset(90, 1.0F)));
    scene->nextDocumentId(91);
    for (const char* const name : { "One", "Two" }) {
        done(Change::hold(subject()));
        lift(*face, LIFT);
        done(Change::add(subject(), name));
    }
    BOOST_CHECK(stack(*face) == (Names{ "One>One", "Two>Two", "Offset>" }));
    BOOST_CHECK(shown(*face)[0] == rest[0] + LIFT * 2.0F + glm::vec3(1.0F, 0.0F, 0.0F));
}

/**
 * Both items of one geometry blend one target, each by its own weight. A rename is followed by
 * both, and a removal takes the blend shape from both with its curve. Undo puts all of it back.
 **/
BOOST_FIXTURE_TEST_CASE(items_share_a_target_test, Bench) {
    done(Change::hold(subject()));
    lift(*face, LIFT);
    done(Change::add(subject(), "Smile"));
    done(Change::use({ .scene = scene, .mesh = twin }, "Smile"));
    BOOST_CHECK(stack(*twin) == Names{ "Smile>Smile" });
    BOOST_CHECK(shown(*twin) == rest);
    const std::string path = deform::Stack::path(twin->deformers().deformers().front().id, "weight");
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.5F);
    scene->curve(twin->id(), path, curve);
    BOOST_CHECK(shown(*twin)[0] == rest[0] + LIFT * 0.5F);

    const boost::shared_ptr<Change> renamed = done(Change::rename(subject(), { .target = "Smile", .name = "Grin" }));
    BOOST_CHECK(targets() == Names{ "Grin" });
    BOOST_CHECK(stack(*face) == Names{ "Smile>Grin" });
    BOOST_CHECK(stack(*twin) == Names{ "Smile>Grin" });
    BOOST_CHECK(shown(*twin)[0] == rest[0] + LIFT * 0.5F);

    const boost::shared_ptr<Change> removed = done(Change::remove(subject(), "Grin"));
    BOOST_CHECK(targets().empty());
    BOOST_CHECK(face->deformers().empty() && twin->deformers().empty());
    BOOST_CHECK(scene->curves(twin->id()).empty());
    BOOST_CHECK(shown(*face) == rest);
    removed->undo();
    BOOST_CHECK(scene->curves(twin->id()).contains(path));
    BOOST_CHECK(shown(*twin)[0] == rest[0] + LIFT * 0.5F);
    renamed->undo();
    BOOST_CHECK(targets() == Names{ "Smile" });
    BOOST_CHECK(stack(*twin) == Names{ "Smile>Smile" });
}

/**
 * A blend shape is given another target of its geometry. A copy of an item keeps its targets, with
 * a blend shape of its own.
 **/
BOOST_FIXTURE_TEST_CASE(a_blend_shape_changes_its_target_test, Bench) {
    for (const char* const name : { "One", "Two" }) {
        done(Change::hold(subject()));
        lift(*face, LIFT * (name == std::string("One") ? 1.0F : 4.0F));
        done(Change::add(subject(), name));
    }
    BOOST_CHECK(shown(*face)[0] == rest[0] + LIFT * 5.0F);
    done(Change::use(subject("One"), "Two"));
    BOOST_CHECK(stack(*face) == (Names{ "One>Two", "Two>Two" }));
    BOOST_CHECK(shown(*face)[0] == rest[0] + LIFT * 8.0F);

    v3d::editor::command::duplicate(scene, { face })->redo();
    const boost::shared_ptr<Mesh> made = v3d::editor::scene::item::as<Mesh>(scene->items().back());
    BOOST_REQUIRE(made && made != face);
    BOOST_CHECK(made->geometry() != face->geometry());
    BOOST_CHECK(shown(*made)[0] == rest[0] + LIFT * 8.0F);
    BOOST_CHECK(made->deformers().deformers()[0].id != face->deformers().deformers()[0].id);
}

/**
 * A change with nothing to do says so, and one that cannot be made says why. Neither changes
 * anything.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused_test, Bench) {
    BOOST_CHECK_EQUAL(refused(Change::add(subject(), "")),
        "add blend shape target: hold the shape of Face before the edit, or name a mesh to copy");
    BOOST_CHECK_EQUAL(refused(Change::release(subject())), "release shape: Face holds no shape");
    done(Change::hold(subject()));
    const Change::Made again = Change::hold(subject());
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK((*again)->empty());
    BOOST_CHECK_EQUAL(refused(Change::add(subject(), "")), "add blend shape target: no vertex of Face has moved since its shape was held");
    done(Change::release(subject()));
    BOOST_CHECK(deform::heldShape(face->geometry()->attributes()) == nullptr);

    BOOST_CHECK_EQUAL(refused(Change::use(subject(), "Smile")), "use blend shape target: Face has no blend shape target called Smile");
    BOOST_CHECK_EQUAL(refused(Change::remove(subject(), "Smile")), "remove blend shape target: Face has no blend shape target called Smile");
    BOOST_CHECK_EQUAL(refused(Change::rename(subject(), { .target = "Smile", .name = "Grin" })),
        "rename blend shape target: Face has no blend shape target called Smile");
    BOOST_REQUIRE(scene->deformers(face->id(), v3d::editor::test::offset(90, 1.0F)));
    scene->nextDocumentId(91);
    done(Change::hold(subject()));
    lift(*face, LIFT);
    done(Change::add(subject(), ""));
    BOOST_CHECK(targets() == Names{ "Target" });
    BOOST_CHECK_EQUAL(refused(Change::rename(subject(), { .target = "Target", .name = "" })), "rename blend shape target: a name is given");
    BOOST_CHECK_EQUAL(refused(Change::use(subject("Offset"), "Target")), "use blend shape target: Offset is not a blend shape");
    BOOST_CHECK_EQUAL(refused(Change::use(subject("Bow"), "Target")), "use blend shape target: Face has no deformer called Bow");
    BOOST_CHECK((*Change::use(subject("Target"), "Target"))->empty());
    BOOST_CHECK((*Change::rename(subject(), { .target = "Target", .name = "Target" }))->empty());
    BOOST_CHECK(!Change::hold({ .scene = scene, .mesh = boost::make_shared<Mesh>(v3d::brep::plane()) }).has_value());
}

/**
 * A modelling operation carries the targets of the mesh it changes, and says how many. The mesh
 * goes on blending, and undo puts back the targets it had.
 **/
BOOST_AUTO_TEST_CASE(an_edit_of_the_parts_carries_the_targets_test) {
    v3d::editor::document::Document document(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_blend_parts");
    BOOST_REQUIRE(document.createPrimitive(v3d::editor::document::Document::Primitive::Plane).has_value());
    const boost::shared_ptr<Mesh> plane = document.scene()->selected<Mesh>().front();
    const Change::Subject subject{ .scene = document.scene(), .mesh = plane };
    BOOST_REQUIRE(document.deform(Change::hold(subject)).has_value());
    Bench::lift(*plane, LIFT);
    BOOST_REQUIRE(document.deform(Change::add(subject, "Smile")).has_value());
    const deform::PerPoint before = *deform::targetNamed(plane->geometry()->attributes(), "Smile");

    document.scene()->components().select(plane->id(), v3d::editor::scene::item::Component::Face, 0, true);
    const v3d::editor::document::Outcome done = document.extrudeFaces();
    BOOST_REQUIRE(done.has_value());
    BOOST_CHECK_EQUAL(done->message, "extruded the selected faces, and carried 1 blend shape target");
    const deform::PerPoint after = *deform::targetNamed(plane->geometry()->attributes(), "Smile");
    BOOST_REQUIRE_EQUAL(after.size(), 8U);
    // the copy of the raised corner is raised with it
    BOOST_CHECK_EQUAL(std::ranges::count(after, LIFT), 2);
    BOOST_REQUIRE(document.undo().has_value());
    BOOST_CHECK(*deform::targetNamed(plane->geometry()->attributes(), "Smile") == before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
