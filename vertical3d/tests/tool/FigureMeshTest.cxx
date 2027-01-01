/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/src/tool/Picker.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/tests/support/CutOut.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <set>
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

namespace command = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace outline = v3d::editor::scene::item::flat::outline;
using v3d::editor::scene::item::Component;
using v3d::editor::selection::SelectMask;
using v3d::editor::test::CutOut;
using v3d::editor::test::look;
using v3d::editor::test::plain;
using v3d::editor::tool::Picker;
using v3d::editor::view::ViewPort;

/**
 * A square mesh on the arm with two points inside it, side by side, and the arm the one joint
 * selected. The front view is four units across, so a unit is a hundred pixels.
 **/
struct Sheet : CutOut {
    static constexpr v3d::brep::Index LEFT = 4;
    static constexpr v3d::brep::Index RIGHT = 5;

    Sheet() :
        CutOut("mesh"),
        arm(joint("arm", root)),
        held(boost::shared_ptr<void>(), &scene),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        dragger(held, nullptr) {
        image("sheet.png", plain(glm::u8vec4(255U)));
        slot("sheet", *arm, "sheet.png", { .size = glm::vec2(1.0F) });
        const std::vector<glm::vec2> points{ { -0.5F, -0.5F }, { 0.5F, -0.5F }, { 0.5F, 0.5F }, { -0.5F, 0.5F }, { -0.2F, 0.0F }, { 0.2F, 0.0F } };
        done(command::makeMesh(subject("sheet"), { .points = points, .triangles = { 0, 1, 5, 0, 5, 4, 1, 2, 5, 2, 3, 4, 2, 4, 5, 3, 0, 4 } }));
        scene.deselect();
        arm->selected(true);
        picker.figures(figures);

        v3d::type::camera::Profile profile("front");
        profile.orthographic(true);
        profile.orthoZoom(2.0F);
        profile.eye(glm::vec3(0.0F, 0.0F, 5.0F));
        profile.lookat(glm::vec3(0.0F));
        profile.clipping(glm::vec2(0.1F, 100.0F));
        view = boost::make_shared<ViewPort>("front", profile);
        view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        dragger.commands(history);
        dragger.view(view);
        dragger.mode(v3d::editor::tool::Transform::Mode::Translate);
    }

    static void done(const command::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    command::Change::Subject subject(const std::string& name) const {
        return { .scene = held, .figure = figure, .slot = name, .region = name };
    }

    /**
     * Put a slot on the root that shows a mesh linked to the sheet.
     **/
    void link() {
        slot("glove", *root, "sheet.png", { .size = glm::vec2(1.0F) });
        done(command::linkMesh(subject("sheet"), {}, { .slot = "glove", .name = "linked" }));
        done(command::showInSlot({ .scene = held, .figure = figure, .slot = "glove" }, "linked"));
    }

    glm::vec2 screen(const glm::vec2& point) const {
        view->camera()->createProjection();
        view->camera()->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        return glm::vec2(view->camera()->project(glm::vec3(point, 0.0F), viewport));
    }

    Picker::Hit pick(const glm::vec2& at, SelectMask mask) {
        return picker.pick(scene, *view, screen(at), mask);
    }

    /**
     * Pick the part at a point of the world, and select it alone.
     **/
    v3d::brep::Index take(const glm::vec2& at, SelectMask mask) {
        const Picker::Hit hit = pick(at, mask);
        BOOST_REQUIRE(hit.valid);
        BOOST_CHECK_EQUAL(hit.item, figure->id());
        dragger.mask(mask);
        scene.components().clear();
        scene.components().select(figure->id(), mask == SelectMask::Edge ? Component::Edge : Component::Vertex, hit.component, true);
        return hit.component;
    }

    /**
     * Hold the x handle, and take it along x by each of some distances from where it was.
     **/
    void drag(const std::vector<float>& along) {
        const glm::vec2 handle = screen(glm::vec2(dragger.target().pivot())) + glm::vec2(45.0F, 0.0F);
        dragger.motion(handle);
        dragger.button(1, true, handle);
        BOOST_REQUIRE(dragger.dragging());
        glm::vec2 last = handle;
        for (const float each : along) {
            last = handle + glm::vec2(each * 100.0F, 0.0F);
            dragger.motion(last);
        }
        dragger.button(1, false, last);
    }

    const v3d::brep::BRep& mesh() const {
        return *figure->setup().attachments.front().geometry();
    }

    glm::vec2 point(v3d::brep::Index vertex) const {
        return { mesh().vertex(vertex)->point() };
    }

    /**
     * The two vertices each selected edge joins.
     **/
    std::vector<outline::Ends> chosen() const {
        std::vector<outline::Ends> ends;
        for (const outline::Edge& edge : outline::edgesAt(figure->setup(), scene.components().of(figure->id(), Component::Edge))) {
            ends.push_back(edge.ends);
        }
        return ends;
    }

    boost::shared_ptr<flat::Joint> arm;
    // the case's scene, which outlives the commands
    boost::shared_ptr<v3d::editor::scene::Scene> held;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    v3d::editor::tool::Transform dragger;
    boost::shared_ptr<ViewPort> view;
    Picker picker;
};

void beside(const glm::vec2& one, const glm::vec2& other) {
    BOOST_CHECK_MESSAGE(glm::distance(one, other) < 0.02F, one.x << ", " << one.y << " is not " << other.x << ", " << other.y);
}

BOOST_AUTO_TEST_SUITE(figure_mesh_test)

/**
 * A point of a mesh is picked where its joint has it and goes with the cursor, and only it moves.
 * An undo puts it back to the last bit.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_of_a_mesh_is_picked_and_moved, Sheet) {
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.0F), .rotation = 90.0F, .scale = glm::vec2(2.0F, 1.0F) } });
    // the joint turns by a quarter and doubles x, so the point at (0.2, 0) is at (0.5, 0.4)
    BOOST_CHECK_EQUAL(take(glm::vec2(0.5F, 0.4F), SelectMask::Vertex), RIGHT);
    BOOST_CHECK_SMALL(glm::distance(dragger.target().pivot(), glm::vec3(0.5F, 0.4F, 0.0F)), 1e-4F);
    const std::string before = look(scene);
    const std::vector<glm::vec2> was{ point(0), point(1), point(2), point(3), point(LEFT) };
    drag({ 0.1F, 0.2F });
    beside(point(RIGHT), glm::vec2(0.2F, -0.2F));
    for (v3d::brep::Index vertex = 0; vertex < was.size(); vertex++) {
        BOOST_CHECK(point(vertex) == was[vertex]);
    }
    BOOST_CHECK_EQUAL(pick(glm::vec2(0.7F, 0.4F), SelectMask::Vertex).component, RIGHT);
    BOOST_CHECK(!pick(glm::vec2(0.5F, 0.4F), SelectMask::Vertex).valid);
    const std::string after = look(scene);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK_EQUAL(look(scene), before);
    BOOST_REQUIRE(history->redo());
    BOOST_CHECK_EQUAL(look(scene), after);
}

/**
 * A point that two joints bend is picked where it is drawn, and goes as far as the cursor. A point
 * with no weight does too, on the joint of the slot.
 **/
BOOST_FIXTURE_TEST_CASE(a_bent_point_of_a_mesh_goes_with_the_cursor, Sheet) {
    done(command::bindRegion(subject("sheet"), { root, arm }));
    done(command::weighRegion(subject("sheet"), { .points = { 0, 1, 2, 3, LEFT, RIGHT }, .joint = root, .weight = 1.0F }));
    done(command::weighRegion(subject("sheet"), { .points = { RIGHT }, .joint = arm, .weight = 0.5F }));
    done(command::weighRegion(subject("sheet"), { .points = { LEFT }, .joint = root, .weight = 0.0F, .whole = false }));
    arm->pose({ .own = { .translation = glm::vec2(0.0F, 0.6F) } });
    BOOST_CHECK_EQUAL(take(glm::vec2(0.2F, 0.3F), SelectMask::Vertex), RIGHT);
    drag({ 0.15F });
    BOOST_CHECK_EQUAL(pick(glm::vec2(0.35F, 0.3F), SelectMask::Vertex).component, RIGHT);
    BOOST_CHECK(!pick(glm::vec2(0.2F, 0.3F), SelectMask::Vertex).valid);

    BOOST_CHECK_EQUAL(take(glm::vec2(-0.2F, 0.6F), SelectMask::Vertex), LEFT);
    drag({ -0.15F });
    BOOST_CHECK_EQUAL(pick(glm::vec2(-0.35F, 0.6F), SelectMask::Vertex).component, LEFT);
}

/**
 * The points of a linked mesh are its source's, where the linked mesh is, whether or not joints
 * bend it. A drag of one moves the source's point as the linked mesh stands.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_has_the_points_of_its_source, Sheet) {
    arm->pose({ .own = {}, .rest = { .translation = glm::vec2(0.3F, 0.0F) } });
    link();
    arm->selected(false);
    root->selected(true);
    for (const bool bound : { false, true }) {
        BOOST_TEST_CONTEXT("bound " << bound) {
            root->pose({});
            arm->pose({ .own = {}, .rest = { .translation = glm::vec2(0.3F, 0.0F) } });
            if (bound) {
                done(command::bindRegion(subject("sheet"), { arm }));
            }
            // unbound, the linked mesh goes with the root from where its source rests. The source
            // goes up with the arm, and the linked mesh with it when the arm bends both
            arm->pose({ .own = { .translation = glm::vec2(0.0F, 0.8F) }, .rest = { .translation = glm::vec2(0.3F, 0.0F) } });
            root->pose({ .own = { .translation = glm::vec2(-0.6F, -0.4F), .rotation = 90.0F } });
            const glm::vec2 shown = bound ? glm::vec2(-1.4F, 0.1F) : glm::vec2(-0.6F, 0.1F);
            BOOST_CHECK_EQUAL(take(shown, SelectMask::Vertex), RIGHT);
            BOOST_CHECK_SMALL(glm::distance(dragger.target().pivot(), glm::vec3(shown, 0.0F)), 1e-4F);
            drag({ 0.2F });
            beside(point(RIGHT), glm::vec2(0.2F, -0.2F));
            BOOST_CHECK_EQUAL(pick(shown + glm::vec2(0.2F, 0.0F), SelectMask::Vertex).component, RIGHT);
            BOOST_REQUIRE(history->undo());
        }
    }
    // with both on a selected joint, the source is the one the handles are at
    done(command::unbindRegion(subject("sheet")));
    arm->selected(true);
    take(glm::vec2(-0.6F, 0.1F), SelectMask::Vertex);
    BOOST_CHECK_SMALL(glm::distance(dragger.target().pivot(), glm::vec3(-1.4F, 0.1F, 0.0F)), 1e-4F);
}

/**
 * A point that is dragged takes the image with it, or slides over it while the image stays. The
 * choice made during a drag is for the next one.
 **/
BOOST_FIXTURE_TEST_CASE(a_dragged_point_takes_the_image_or_slides_over_it, Sheet) {
    const boost::shared_ptr<v3d::editor::tool::MeshSettings> settings = boost::make_shared<v3d::editor::tool::MeshSettings>();
    dragger.meshes(settings);
    const auto uv = [this]() {
        const std::vector<glm::vec2>& uvs = *mesh().attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
        v3d::brep::Index half = 0;
        while (mesh().edge(half)->vertex() != RIGHT) {
            half++;
        }
        return uvs[half];
    };
    const glm::vec2 was = uv();
    take(glm::vec2(0.2F, 0.0F), SelectMask::Vertex);
    drag({ 0.1F });
    BOOST_CHECK(uv() == was);
    settings->imageStays = true;
    take(glm::vec2(0.3F, 0.0F), SelectMask::Vertex);
    drag({ -0.1F, -0.2F });
    beside(point(RIGHT), glm::vec2(0.1F, 0.0F));
    BOOST_CHECK_GT(glm::distance(uv(), was), 0.1F);
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK(uv() == was);
}

/**
 * An edge is picked along its length and moves both its ends. A click selects it, and another click
 * lets it go. A mask that takes faces takes nothing of a figure's mesh.
 **/
BOOST_FIXTURE_TEST_CASE(an_edge_of_a_mesh_is_picked_and_moved, Sheet) {
    take(glm::vec2(-0.5F, 0.1F), SelectMask::Edge);
    BOOST_REQUIRE_EQUAL(chosen().size(), 1U);
    BOOST_CHECK((chosen().front() == outline::Ends{ 0, 3 }));
    drag({ 0.1F });
    beside(point(0), glm::vec2(-0.4F, -0.5F));
    beside(point(3), glm::vec2(-0.4F, 0.5F));
    beside(point(LEFT), glm::vec2(-0.2F, 0.0F));
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    // the nearest of the edges the click is close to
    take(glm::vec2(0.46F, 0.497F), SelectMask::Edge);
    BOOST_CHECK((chosen().front() == outline::Ends{ 2, 3 }));
    take(glm::vec2(0.47F, 0.46F), SelectMask::Edge);
    BOOST_CHECK((chosen().front() == outline::Ends{ 2, 5 }));
    take(glm::vec2(0.497F, 0.46F), SelectMask::Edge);
    BOOST_CHECK((chosen().front() == outline::Ends{ 1, 2 }));
    BOOST_CHECK(!pick(glm::vec2(0.0F, -0.45F), SelectMask::Face).valid);

    v3d::editor::tool::Select select(held, nullptr);
    select.figures(figures);
    select.view(view);
    select.mask(SelectMask::Edge);
    select.button(1, true, screen(glm::vec2(0.5F, 0.1F)));
    select.button(1, false, screen(glm::vec2(0.5F, 0.1F)));
    BOOST_REQUIRE_EQUAL(chosen().size(), 1U);
    BOOST_CHECK((chosen().front() == outline::Ends{ 1, 2 }));
    select.button(1, true, screen(glm::vec2(0.5F, 0.1F)));
    BOOST_CHECK(chosen().empty());
}

/**
 * A rectangle takes each point in it and each edge with both ends in it, while the view shows
 * figures and the joint is selected. A joint that is not selected keeps its points from a drag too.
 **/
BOOST_FIXTURE_TEST_CASE(a_rectangle_takes_the_parts_of_a_mesh, Sheet) {
    const auto within = [this](const glm::vec2& low, const glm::vec2& high, SelectMask mask) {
        std::set<unsigned int> parts;
        for (const Picker::Hit& hit : picker.inside(scene, *view, screen(low), screen(high), mask)) {
            BOOST_CHECK_EQUAL(hit.item, figure->id());
            parts.insert(hit.component);
        }
        return parts.size();
    };
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Vertex), 6U);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Edge), 11U);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.3F), glm::vec2(0.3F), SelectMask::Vertex), 2U);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.3F), glm::vec2(0.3F), SelectMask::Edge), 1U);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Handle), 0U);
    view->show(ViewPort::SHOW_FIGURE, false);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Vertex), 0U);
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Edge), 0U);
    view->show(ViewPort::SHOW_FIGURE, true);

    take(glm::vec2(0.2F, 0.0F), SelectMask::Vertex);
    BOOST_CHECK(!dragger.target().empty());
    arm->selected(false);
    root->selected(true);
    BOOST_CHECK(dragger.target().empty());
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Vertex), 0U);
    root->selected(false);
    figure->selected(true);
    BOOST_CHECK(!dragger.target().empty());
    BOOST_CHECK_EQUAL(within(glm::vec2(-0.6F), glm::vec2(0.6F), SelectMask::Vertex), 6U);
}

/**
 * A point that passes another has the mesh cut again. A drag that comes back leaves the mesh as it
 * was, with nothing to undo.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_cut_again_as_a_point_passes_another, Sheet) {
    const std::vector<outline::Ends> before = outline::endsOf(mesh());
    take(glm::vec2(-0.2F, 0.0F), SelectMask::Vertex);
    const flat::Setup was = figure->setup();
    drag({ 0.55F, 0.0F });
    BOOST_CHECK(figure->setup() == was);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    drag({ 0.55F });
    beside(point(LEFT), glm::vec2(0.35F, 0.0F));
    BOOST_CHECK(outline::endsOf(mesh()) != before);
    BOOST_CHECK(mesh().validateStrict().has_value());
    for (v3d::brep::Index face = 0; face < mesh().faceCount(); face++) {
        BOOST_CHECK_GT(mesh().face(face)->normal().z * was.attachments.front().geometry()->face(0)->normal().z, 0.0F);
    }
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK(outline::endsOf(mesh()) == before);
}

/**
 * A selected edge stays selected while the mesh is cut again under it, and through an undo and a
 * redo, though its number changes.
 **/
BOOST_FIXTURE_TEST_CASE(a_selected_edge_is_kept_as_the_mesh_is_cut, Sheet) {
    const outline::Ends edge{ 3, LEFT };
    flat::Setup setup = figure->setup();
    const boost::shared_ptr<v3d::brep::BRep> fixed = boost::make_shared<v3d::brep::BRep>(mesh());
    BOOST_REQUIRE(v3d::brep::flat::fixEdges(*fixed, { edge }).has_value());
    setup.attachments.front().geometry(fixed);
    BOOST_REQUIRE(figure->setup(setup).has_value());

    const std::vector<outline::Ends> before = outline::endsOf(mesh());
    take(glm::vec2(-0.38F, 0.3F), SelectMask::Edge);
    BOOST_REQUIRE_EQUAL(chosen().size(), 1U);
    BOOST_REQUIRE(chosen().front() == edge);
    const std::vector<v3d::brep::Index> number = scene.components().of(figure->id(), Component::Edge);
    const auto kept = [&]() { return chosen().size() == 1 && chosen().front() == edge; };
    drag({ 0.3F, 0.55F });
    BOOST_REQUIRE(outline::endsOf(mesh()) != before);
    BOOST_CHECK(scene.components().of(figure->id(), Component::Edge) != number);
    BOOST_CHECK(kept());
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK(scene.components().of(figure->id(), Component::Edge) == number);
    BOOST_REQUIRE(history->redo());
    BOOST_CHECK(kept());
}

/**
 * A point that would leave the outline stops where the mesh could last take it, and the handles go
 * on with the cursor.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_stops_at_the_outline, Sheet) {
    take(glm::vec2(0.2F, 0.0F), SelectMask::Vertex);
    const std::vector<outline::Ends> before = outline::endsOf(mesh());
    drag({ 0.2F, 0.9F });
    beside(point(RIGHT), glm::vec2(0.4F, 0.0F));
    BOOST_CHECK(outline::endsOf(mesh()) == before);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    // from outside and back in again
    BOOST_REQUIRE(history->undo());
    take(glm::vec2(0.2F, 0.0F), SelectMask::Vertex);
    drag({ 0.9F, 0.1F });
    beside(point(RIGHT), glm::vec2(0.3F, 0.0F));
}

/**
 * A point of a mesh that is dragged along another it is welded to has the weights of the place it
 * is at, at every move. A drag that comes back leaves everything as it was. An undo puts back the
 * whole figure.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_applies_the_welds, Sheet) {
    done(command::bindRegion(subject("sheet"), { root, arm }));
    done(command::weighRegion(subject("sheet"), { .points = { 0, 1, 2, 3, LEFT, RIGHT }, .joint = root, .weight = 1.0F }));
    done(command::weighRegion(subject("sheet"), { .points = { 2 }, .joint = arm, .weight = 1.0F }));
    // it stands on the upper side of the sheet, which goes from the root to the arm along x
    slot("hem", *arm, "sheet.png", { .size = glm::vec2(1.0F) });
    done(command::makeMesh(subject("hem"), { .points = { { 0.0F, 0.5F }, { 0.45F, 0.5F }, { 0.0F, 0.9F }, { 0.45F, 0.9F } }, .triangles = { 0, 1, 3, 0, 3, 2 } }));
    done(command::bindRegion(subject("hem"), { root, arm }));
    done(command::mesh::weld(subject("hem"), { .slot = "sheet", .region = "sheet" }, 0.01F));
    const auto weight = [this]() {
        const v3d::brep::BRep& hem = *figure->setup().attachments.back().geometry();
        return v3d::brep::weight::weightOf(hem, 0, *v3d::brep::weight::groupNamed(hem, "arm"));
    };
    BOOST_CHECK_CLOSE(weight(), 0.5F, 0.1F);
    scene.deselect();
    arm->selected(true);
    const flat::Setup before = figure->setup();
    take(glm::vec2(0.0F, 0.5F), SelectMask::Vertex);
    const auto follow = [&](const std::vector<float>& along) {
        const glm::vec2 handle = screen(glm::vec2(dragger.target().pivot())) + glm::vec2(45.0F, 0.0F);
        dragger.motion(handle);
        dragger.button(1, true, handle);
        BOOST_REQUIRE(dragger.dragging());
        glm::vec2 last = handle;
        for (const float each : along) {
            last = handle + glm::vec2(each * 100.0F, 0.0F);
            dragger.motion(last);
            BOOST_CHECK_SMALL(weight() - (0.5F + each), 0.02F);
        }
        dragger.button(1, false, last);
    };
    follow({ 0.1F, -0.2F, 0.3F, 0.0F });
    BOOST_CHECK(figure->setup() == before);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    follow({ 0.1F, 0.2F });
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK(figure->setup() == before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
