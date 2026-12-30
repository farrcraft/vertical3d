/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>
#include <vertical3d/tests/support/render/Framed.h>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace film = v3d::moya::film;
using v3d::editor::test::ALLOWED;
using v3d::editor::test::Framed;

BOOST_AUTO_TEST_SUITE(cat_render_test)

/**
 * The cat's normals taken from its export. The editor finds a bent mesh's normals from its bent
 * points, and moya.exe turns the normals of the stage with the joints instead. Where a mesh has
 * none, moya.exe finds them as the editor does, so the two then shade one shape alike.
 **/
constexpr const char* DERIVED = "\nover \"root\"\n{\n    over \"Cat\"\n    {\n        normal3f[] normals = None\n    }\n}\n";

/**
 * moya.exe skins the cat's USD export itself, through Hydra, and renders it as the editor renders
 * the shape its own skin gives, in the stretch and with a paw lifted. The cat as it was modelled
 * renders apart from both.
 *
 * Covers the base: 256c836c5 has the cat, and moya read skins before that. Checked by moving each
 * point 0.01 along x at the end of deform::Skin::apply(), which fails this case on both frames.
 **/
BOOST_AUTO_TEST_CASE(the_cats_skeleton_renders_as_the_editors_skin_does) {
    const v3d::editor::headless::Scratch scratch("render_cat");
    const v3d::editor::headless::Ran ran = v3d::editor::headless::headlessHere("data/scripts/examples/cat.ts", scratch.project());
    BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
    for (const int frame : { 25, 73 }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            const Framed cat(scratch.project(), "cat", frame);
            const film::Snapshot seen = cat.viewed();
            v3d::editor::test::checkAlike(cat.staged(DERIVED), seen);

            v3d::editor::scene::Scene& scene = *cat.document()->scene();
            const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::headless::onlyMesh(scene, "Cat");
            BOOST_REQUIRE(scene.deformers(mesh->id(), {}));
            BOOST_TEST(film::furthest(seen, cat.viewed()).sigmas > ALLOWED);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
