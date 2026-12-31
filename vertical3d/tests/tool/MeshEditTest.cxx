/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/Index.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/MeshEdit.h>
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
using flat::outline::Ends;
using v3d::editor::scene::item::Component;
using v3d::editor::test::CutOut;
using v3d::editor::test::look;
using v3d::editor::test::plain;
using v3d::editor::tool::MeshEdit;

/**
 * A square mesh on the arm with two points inside it, side by side, and the arm the one joint
 * selected. The front view is four units across, so a unit is a hundred pixels.
 **/
struct Sheet : CutOut {
    static constexpr v3d::brep::Index LEFT = 4;
    static constexpr v3d::brep::Index RIGHT = 5;
    static constexpr v3d::brep::Index ADDED = 6;

    Sheet() :
        CutOut("mesh_edit"),
        arm(joint("arm", root)),
        held(boost::shared_ptr<void>(), &scene),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        tool({ .scene = held, .figures = figures, .change = [this](const command::Change::Made& made) { change(made); },
            .refuse = [this](const std::string& reason) { refused.push_back(reason); } }) {
        image("sheet.png", plain(glm::u8vec4(255U)));
        slot("sheet", *arm, "sheet.png", { .size = glm::vec2(1.0F) });
        const std::vector<glm::vec2> points{ { -0.5F, -0.5F }, { 0.5F, -0.5F }, { 0.5F, 0.5F }, { -0.5F, 0.5F }, { -0.2F, 0.0F }, { 0.2F, 0.0F } };
        done(command::makeMesh(subject("sheet"), { .points = points, .triangles = { 0, 1, 5, 0, 5, 4, 1, 2, 5, 2, 3, 4, 2, 4, 5, 3, 0, 4 } }));
        scene.deselect();
        arm->selected(true);

        v3d::type::camera::Profile profile("front");
        profile.orthographic(true);
        profile.orthoZoom(2.0F);
        profile.eye(glm::vec3(0.0F, 0.0F, 5.0F));
        profile.lookat(glm::vec3(0.0F));
        profile.clipping(glm::vec2(0.1F, 100.0F));
        view = boost::make_shared<v3d::editor::view::ViewPort>("front", profile);
        view->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        tool.view(view);
    }

    void change(const command::Change::Made& made) {
        if (!made) {
            refused.push_back(made.error().reason);
        } else if (!(*made)->empty()) {
            history->push(*made);
            (*made)->redo();
        }
    }

    static void done(const command::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    command::Change::Subject subject(const std::string& name) const {
        return { .scene = held, .figure = figure, .slot = name, .region = name };
    }

    glm::vec2 screen(const glm::vec2& point) const {
        view->camera()->createProjection();
        view->camera()->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        return glm::vec2(view->camera()->project(glm::vec3(point, 0.0F), viewport));
    }

    /**
     * Press at a point of the world and let go at another.
     **/
    void drag(const glm::vec2& from, const glm::vec2& to) {
        tool.button(1, true, screen(from));
        tool.motion(screen(to));
        tool.update();
        tool.button(1, false, screen(to));
    }

    void click(const glm::vec2& at) {
        drag(at, at);
    }

    const v3d::brep::BRep& mesh() const {
        return *figure->setup().attachments.front().geometry();
    }

    glm::vec2 point(v3d::brep::Index vertex) const {
        BOOST_REQUIRE_LT(vertex, mesh().vertexCount());
        return { mesh().vertex(vertex)->point() };
    }

    std::vector<v3d::brep::Index> selected() const {
        return scene.components().of(figure->id(), Component::Vertex);
    }

    /**
     * The two points of each fixed edge.
     **/
    std::set<Ends> fixed() const {
        const std::vector<Ends> ends = flat::outline::endsOf(mesh());
        const std::vector<bool>* const marks = mesh().attributes().values<bool>(v3d::brep::flat::FIXED);
        std::set<Ends> found;
        for (std::size_t each = 0; marks != nullptr && each < ends.size(); each++) {
            if ((*marks)[each]) {
                found.insert(ends[each]);
            }
        }
        return found;
    }

    /**
     * Do something with the tool, and check that it is one change that undo takes back.
     **/
    template <typename Act>
    void one(const std::string& name, const Act& act) {
        BOOST_TEST_CONTEXT(name) {
            const std::size_t depth = history->undoDepth();
            const std::string before = look(scene);
            act();
            BOOST_REQUIRE_MESSAGE(refused.empty(), (refused.empty() ? std::string() : refused.back()));
            BOOST_REQUIRE_EQUAL(history->undoDepth(), depth + 1);
            const std::string after = look(scene);
            BOOST_CHECK_EQUAL(history->undo()->name(), name);
            BOOST_CHECK_EQUAL(look(scene), before);
            BOOST_REQUIRE(history->redo());
            BOOST_CHECK_EQUAL(look(scene), after);
        }
    }

    boost::shared_ptr<flat::Joint> arm;
    // the case's scene, which outlives the commands
    boost::shared_ptr<v3d::editor::scene::Scene> held;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::view::ViewPort> view;
    std::vector<std::string> refused;
    MeshEdit tool;
};

void beside(const glm::vec2& one, const glm::vec2& other) {
    BOOST_CHECK_MESSAGE(glm::distance(one, other) < 0.02F, one.x << ", " << one.y << " is not " << other.x << ", " << other.y);
}

BOOST_AUTO_TEST_SUITE(mesh_edit_test)

/**
 * A click adds a point inside a mesh or on its outline, where the button is let go. The point is
 * then selected. A click on a point selects it and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_click_adds_a_point, Sheet) {
    BOOST_CHECK(!tool.takes(screen(glm::vec2(0.0F))));
    tool.mode(MeshEdit::Mode::Draw);
    BOOST_CHECK(tool.takes(screen(glm::vec2(0.0F))));
    one("add points", [this]() { drag(glm::vec2(0.0F, 0.4F), glm::vec2(0.0F, -0.3F)); });
    beside(point(ADDED), glm::vec2(0.0F, -0.3F));
    BOOST_CHECK(selected() == std::vector<v3d::brep::Index>{ ADDED });
    one("add point on edge", [this]() { click(glm::vec2(0.1F, 0.48F)); });
    beside(point(ADDED + 1), glm::vec2(0.1F, 0.5F));
    BOOST_CHECK_EQUAL(point(ADDED + 1).y, 0.5F);

    const std::size_t depth = history->undoDepth();
    click(glm::vec2(-0.2F, 0.03F));
    BOOST_CHECK(selected() == std::vector<v3d::brep::Index>{ LEFT });
    BOOST_CHECK_EQUAL(history->undoDepth(), depth);
    BOOST_CHECK(refused.empty());
}

/**
 * A mesh whose joint is turned and stretched takes a point where it is shown.
 **/
BOOST_FIXTURE_TEST_CASE(a_point_goes_where_the_mesh_is_shown, Sheet) {
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.0F), .rotation = 90.0F, .scale = glm::vec2(2.0F, 1.0F) } });
    tool.mode(MeshEdit::Mode::Draw);
    // the joint turns by a quarter and doubles x, so the place (0, -0.3) is at (0.8, 0)
    one("add points", [this]() { click(glm::vec2(0.8F, 0.0F)); });
    beside(point(ADDED), glm::vec2(0.0F, -0.3F));
    // a bent mesh takes one where its triangles are shown
    done(command::bindRegion(subject("sheet"), { root, arm }));
    done(command::weighRegion(subject("sheet"), { .points = { 0, 1, 2, 3, LEFT, RIGHT, ADDED }, .joint = arm, .weight = 1.0F }));
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 0.2F), .rotation = 90.0F, .scale = glm::vec2(2.0F, 1.0F) } });
    one("add points", [this]() { click(glm::vec2(0.8F, -0.4F)); });
    beside(point(ADDED + 1), glm::vec2(-0.3F, -0.3F));
}

/**
 * A drag from a point fixes an edge to another, or adds a point with an edge to it, inside the mesh
 * or on its outline. Each is one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_from_a_point_draws_an_edge, Sheet) {
    tool.mode(MeshEdit::Mode::Draw);
    one("fix edges", [this]() { drag(glm::vec2(-0.2F, 0.0F), glm::vec2(0.5F, 0.5F)); });
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 2, LEFT } }));
    one("draw edge", [this]() { drag(glm::vec2(0.2F, 0.0F), glm::vec2(0.1F, -0.3F)); });
    beside(point(ADDED), glm::vec2(0.1F, -0.3F));
    BOOST_CHECK(fixed() == (std::set<Ends>{ { 2, LEFT }, { RIGHT, ADDED } }));
    BOOST_CHECK(selected() == std::vector<v3d::brep::Index>{ ADDED });
    one("draw edge", [this]() { drag(glm::vec2(0.1F, -0.3F), glm::vec2(0.1F, -0.48F)); });
    BOOST_CHECK_EQUAL(point(ADDED + 1).y, -0.5F);
    BOOST_CHECK(fixed().contains(Ends{ ADDED, ADDED + 1 }));
    // onto a fixed edge, which then runs through the new point
    one("draw edge", [this]() { drag(glm::vec2(-0.5F, 0.5F), glm::vec2(0.15F, 0.25F)); });
    BOOST_CHECK(!fixed().contains(Ends{ 2, LEFT }));
    BOOST_CHECK(fixed().contains(Ends{ 2, ADDED + 2 }) && fixed().contains(Ends{ LEFT, ADDED + 2 }) && fixed().contains(Ends{ 3, ADDED + 2 }));
}

/**
 * Erasing takes a point away, and releases a fixed edge. Anywhere else it does nothing.
 **/
BOOST_FIXTURE_TEST_CASE(erasing_removes_points_and_releases_edges, Sheet) {
    done(command::mesh::fixEdges(subject("sheet"), { { LEFT, RIGHT } }));
    tool.mode(MeshEdit::Mode::Erase);
    for (const glm::vec2& nothing : { glm::vec2(0.0F, 0.3F), glm::vec2(0.0F, 0.5F), glm::vec2(1.5F, 0.0F) }) {
        click(nothing);
        BOOST_REQUIRE_EQUAL(refused.size(), 1U);
        BOOST_CHECK_EQUAL(refused.back(), "erase mesh: the cursor is over no point and no fixed edge");
        refused.clear();
    }
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    one("release edges", [this]() { click(glm::vec2(0.0F, 0.02F)); });
    BOOST_CHECK(fixed().empty());
    one("remove points", [this]() { click(glm::vec2(0.2F, 0.0F)); });
    BOOST_CHECK_EQUAL(mesh().vertexCount(), 5U);
}

/**
 * A press says why it does nothing, and so does a release off the mesh. The tool edits the meshes
 * that are open alone.
 **/
BOOST_FIXTURE_TEST_CASE(a_press_on_nothing_is_refused, Sheet) {
    tool.mode(MeshEdit::Mode::Draw);
    BOOST_CHECK(tool.open());
    click(glm::vec2(1.5F, 0.0F));
    BOOST_REQUIRE_EQUAL(refused.size(), 1U);
    BOOST_CHECK_EQUAL(refused.back(), "draw mesh: the cursor is over no mesh that is open for editing");
    drag(glm::vec2(0.2F, 0.0F), glm::vec2(1.5F, 0.0F));
    BOOST_REQUIRE_EQUAL(refused.size(), 2U);
    BOOST_CHECK_EQUAL(refused.back(), "draw mesh: the cursor is not over the mesh");
    BOOST_CHECK(!tool.dragging());
    arm->selected(false);
    root->selected(true);
    BOOST_CHECK(!tool.open());
    click(glm::vec2(0.2F, 0.0F));
    BOOST_REQUIRE_EQUAL(refused.size(), 3U);
    BOOST_CHECK_EQUAL(refused.back(), "edit mesh: select a figure that shows a mesh, or the joint a mesh stands on");
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
}

/**
 * A linked mesh is edited where it is shown, and its source takes the change.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_edits_its_source, Sheet) {
    slot("glove", *root, "sheet.png", { .size = glm::vec2(1.0F) });
    done(command::linkMesh(subject("sheet"), {}, { .slot = "glove", .name = "linked" }));
    done(command::showInSlot({ .scene = held, .figure = figure, .slot = "glove" }, "linked"));
    arm->pose({ .own = { .translation = glm::vec2(5.0F, 0.0F) } });
    arm->selected(false);
    root->selected(true);
    tool.mode(MeshEdit::Mode::Draw);
    one("add points", [this]() { click(glm::vec2(0.0F, -0.3F)); });
    beside(point(ADDED), glm::vec2(0.0F, -0.3F));
}

/**
 * The views mark what a press would act on, with a line to it from the point that is held. Escape
 * drops the press, and then turns the tool off. A press whose mesh an undo changed is let go.
 **/
BOOST_FIXTURE_TEST_CASE(the_mark_follows_the_cursor, Sheet) {
    const auto over = [this](const glm::vec2& at) {
        tool.motion(screen(at));
        tool.update();
        return tool.mark();
    };
    BOOST_CHECK(!over(glm::vec2(0.2F, 0.02F)));
    tool.mode(MeshEdit::Mode::Draw);
    const MeshEdit::Mark edge = over(glm::vec2(0.2F, 0.02F)).value_or(MeshEdit::Mark{});
    BOOST_CHECK_SMALL(glm::distance(edge.place, glm::vec3(0.2F, 0.0F, 0.0F)), 1e-4F);
    BOOST_CHECK_CLOSE(edge.size, 0.04F, 1.0F);
    BOOST_CHECK(!edge.from);
    BOOST_CHECK(!over(glm::vec2(1.5F, 0.0F)));

    tool.button(1, true, screen(glm::vec2(0.2F, 0.0F)));
    BOOST_CHECK(tool.dragging());
    const MeshEdit::Mark line = over(glm::vec2(0.0F, 0.3F)).value_or(MeshEdit::Mark{});
    BOOST_CHECK_SMALL(glm::distance(line.from.value_or(glm::vec3(9.0F)), glm::vec3(0.2F, 0.0F, 0.0F)), 1e-4F);
    BOOST_CHECK(tool.cancel());
    BOOST_CHECK(!tool.dragging());
    BOOST_CHECK(tool.mode() == MeshEdit::Mode::Draw);

    tool.button(1, true, screen(glm::vec2(0.2F, 0.0F)));
    done(command::mesh::removePoints(subject("sheet"), { LEFT }));
    tool.update();
    BOOST_CHECK(!tool.dragging());
    tool.button(1, false, screen(glm::vec2(0.0F, 0.3F)));
    BOOST_CHECK(refused.empty());
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    tool.mode(MeshEdit::Mode::Erase);
    BOOST_CHECK(!over(glm::vec2(0.0F, 0.3F)));
    BOOST_CHECK(over(glm::vec2(0.5F, 0.5F)));
    BOOST_CHECK(tool.cancel());
    BOOST_CHECK(tool.mode() == MeshEdit::Mode::None);
    BOOST_CHECK(!tool.cancel());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
