/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/Arms.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace figure = v3d::editor::command::figure;
namespace weight = v3d::editor::command::weight;
using v3d::brep::weight::brush::Brush;
using v3d::editor::tool::WeightBrush;
using v3d::editor::view::ViewPort;

/**
 * The brush over a figure's sleeve, in a view that faces the figure.
 *
 * The sleeve is a mesh of six points in two squares, modelled along x from 0 to 2. Its first two
 * points follow the root, the last two the joint elbow at x of 1, and the middle two both. The
 * elbow is bent a quarter turn, so the last two are shown at (1.2, 1) and (0.8, 1). In front of the
 * sleeve is a slot called cover, whose region hides all of it. Nothing is selected.
 *
 * The brush is on, paints the group root, and gives every point within 0.3 half a weight more.
 **/
struct Bench : v3d::editor::test::CutOut {
    Bench() :
        CutOut("figure_brush"),
        held(boost::shared_ptr<void>(), &scene),
        elbow(joint("elbow", root)),
        history(boost::make_shared<v3d::editor::command::Stack>()),
        shown(boost::make_shared<v3d::editor::view::weight::Shown>()),
        slots(boost::make_shared<v3d::editor::selection::ChosenSlots>()),
        brush({ .scene = held, .commands = history, .shown = shown, .refuse = [this](const std::string& reason) { refused.push_back(reason); },
            .figures = figures, .slots = slots }),
        view(from(5.0F)) {
        root->length(1.0F);
        elbow->length(1.0F);
        elbow->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        slot("sleeve", *root, "sleeve.png", { .size = glm::vec2(2.0F, 0.4F) });
        slot("cover", *root, "cover.png", { .size = glm::vec2(8.0F, 8.0F) });
        done(figure::makeMesh(subject("sleeve"), { .points = { { 0.0F, -0.2F }, { 0.0F, 0.2F }, { 1.0F, -0.2F }, { 1.0F, 0.2F }, { 2.0F, -0.2F }, { 2.0F, 0.2F } },
            .triangles = { 0, 2, 3, 0, 3, 1, 2, 4, 5, 2, 5, 3 } }));
        done(figure::bindRegion(subject("sleeve"), { root, elbow }));
        done(figure::weighRegion(subject("sleeve"), { .points = { 0, 1 }, .joint = root, .weight = 1.0F }));
        done(figure::weighRegion(subject("sleeve"), { .points = { 2, 3 }, .joint = root, .weight = 0.5F }));
        done(figure::weighRegion(subject("sleeve"), { .points = { 4, 5 }, .joint = elbow, .weight = 1.0F }));
        elbow->pose({ .own = { .rotation = 90.0F }, .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        shown->group = "root";
        brush.view(view);
        brush.painting({ .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 0.3F, .strength = 0.5F } });
        brush.on(true);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    static void done(const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    figure::Change::Subject subject(const std::string& name) const {
        return { .scene = held, .figure = figure, .slot = name, .region = name };
    }

    /** Put the elbow at rest and weld a cuff to the end of the sleeve, from x of 2 to 3. **/
    void cuff() {
        slot("cuff", *root, "cuff.png", { .size = glm::vec2(1.0F, 0.4F) });
        elbow->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        done(figure::makeMesh(subject("cuff"), { .points = { { 2.0F, -0.2F }, { 2.0F, 0.2F }, { 3.0F, -0.2F }, { 3.0F, 0.2F } }, .triangles = { 0, 2, 3, 0, 3, 1 } }));
        done(figure::bindRegion(subject("cuff"), { root, elbow }));
        done(figure::weighRegion(subject("cuff"), { .points = { 0, 1, 2, 3 }, .joint = elbow, .weight = 1.0F }));
        done(figure::mesh::weld(subject("cuff"), { .slot = "sleeve", .region = "sleeve" }, 0.01F));
    }

    /** A view of the figure from a height above or below its plane. **/
    static boost::shared_ptr<ViewPort> from(float height) {
        v3d::type::camera::Profile profile("view");
        profile.orthographic(false);
        profile.fov(60.0F);
        profile.eye(glm::vec3(1.0F, 0.5F, height));
        profile.lookat(glm::vec3(1.0F, 0.5F, 0.0F));
        const boost::shared_ptr<ViewPort> made = boost::make_shared<ViewPort>("view", profile);
        made->resize(glm::vec4(0.0F, 0.0F, 400.0F, 400.0F));
        return made;
    }

    /** Where a place of the figure's plane is on the screen. **/
    glm::vec2 screen(float x, float y) const {
        const boost::shared_ptr<v3d::type::camera::Camera> camera = view->camera();
        camera->createProjection();
        camera->createView();
        int viewport[4] = { 0, 0, 400, 400 };
        return { camera->project(glm::vec3(x, y, 0.0F), viewport) };
    }

    void press(float x, float y) {
        brush.button(1, true, screen(x, y));
        brush.update();
    }

    void drag(float x, float y) {
        brush.motion(screen(x, y));
        brush.update();
    }

    void release(float x, float y) {
        brush.button(1, false, screen(x, y));
    }

    template <typename Change>
    void set(Change change) {
        weight::Painting made = brush.painting();
        change(&made);
        brush.painting(made);
    }

    const flat::Attachment& attachment(const std::string& name) const {
        const std::vector<flat::Attachment>& all = figure->setup().attachments;
        const auto found = std::ranges::find(all, name, &flat::Attachment::name);
        BOOST_REQUIRE(found != all.end());
        return *found;
    }

    /** A point's weight in a group of the painted mesh, or -1 with no such group. **/
    float at(v3d::brep::Index point, const std::string& group) const {
        const v3d::brep::BRep& geometry = *attachment(painted).geometry();
        const std::optional<v3d::brep::Index> place = v3d::brep::weight::groupNamed(geometry, group);
        return place ? v3d::brep::weight::weightOf(geometry, point, *place) : -1.0F;
    }

    /** Every weight of the sleeve in the root and the elbow. **/
    std::vector<float> weights() const {
        std::vector<float> all;
        for (v3d::brep::Index point = 0; point < attachment("sleeve").geometry()->vertexCount(); point++) {
            all.push_back(at(point, "root"));
            all.push_back(at(point, "elbow"));
        }
        return all;
    }

    /** Choose a slot as a click on it does. **/
    void choose(const std::string& name, bool adding = false) {
        const std::vector<flat::Slot>& all = figure->setup().slots;
        slots->click(&scene, { .slot = std::ranges::find(all, name, &flat::Slot::name)->id }, adding);
    }

    /** What the brush says to do before it can paint, or nothing when it can. **/
    std::string wanting() const {
        const auto found = brush.subject();
        return found ? std::string() : found.error().reason;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> held;  /**< the case's scene, which outlives the tools **/
    boost::shared_ptr<flat::Joint> elbow;
    boost::shared_ptr<v3d::editor::command::Stack> history;
    boost::shared_ptr<v3d::editor::view::weight::Shown> shown;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots;
    std::vector<std::string> refused;
    std::string painted = "sleeve";     /**< whose weights at() gives **/
    WeightBrush brush;
    boost::shared_ptr<ViewPort> view;
};

BOOST_AUTO_TEST_SUITE(figure_brush_test)

/**
 * A drag over a bent sleeve paints it where it is shown, through the part in front of it. The whole
 * drag is one command, and gives the figure what weight::paint() gives for the same places.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_paints_a_bent_mesh, Bench) {
    choose("sleeve");
    const flat::Setup before = figure->setup();
    press(1.15F, 0.95F);
    BOOST_CHECK(brush.dragging());
    BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
    BOOST_CHECK_EQUAL(at(4, "elbow"), 0.5F);
    BOOST_CHECK_EQUAL(at(5, "root"), 0.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    drag(0.85F, 0.95F);
    BOOST_CHECK_EQUAL(at(5, "root"), 0.5F);
    drag(1.15F, 0.95F);
    BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
    release(1.15F, 0.95F);
    BOOST_CHECK(!brush.dragging());
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    const std::vector<float> after = weights();
    BOOST_CHECK_EQUAL(history->undo()->name(), "paint weights");
    BOOST_CHECK(figure->setup() == before);

    const weight::Target target{ .scene = held, .part = subject("sleeve") };
    weight::Painting painting = brush.painting();
    painting.group = "root";
    const auto shares = weight::stroked(target, painting.brush, { { 1.15F, 0.95F, 0.0F }, { 0.85F, 0.95F, 0.0F } }, std::nullopt);
    BOOST_REQUIRE_MESSAGE(shares.has_value(), (shares ? std::string() : shares.error().reason));
    const weight::Change::Made scripted = weight::paint(target, painting, *shares);
    BOOST_REQUIRE(scripted.has_value());
    BOOST_CHECK_EQUAL((*scripted)->said(), "painted 2 points of sleeve in root");
    (*scripted)->redo();
    BOOST_TEST(weights() == after, boost::test_tools::per_element());
    BOOST_CHECK(refused.empty());
}

/**
 * The brush lies on a figure's mesh and paints it from behind too, in a view that leaves out the
 * backs of faces. A view that hides figures has no brush on them.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_painted_from_both_sides, Bench) {
    choose("sleeve");
    for (const float height : { 5.0F, -5.0F }) {
        BOOST_TEST_CONTEXT("from " << height) {
            view = from(height);
            brush.view(view);
            BOOST_REQUIRE(view->display().cull == ViewPort::Cull::Back);
            drag(1.15F, 0.95F);
            const v3d::editor::view::weight::Cursor cursor = brush.cursor(*view).value_or(v3d::editor::view::weight::Cursor{});
            BOOST_CHECK_SMALL(glm::distance(cursor.middle, glm::vec3(1.15F, 0.95F, 0.0F)), 0.02F);
            press(1.15F, 0.95F);
            release(1.15F, 0.95F);
            BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
            BOOST_REQUIRE(history->undo());
        }
    }
    // where the sleeve was modelled there is nothing of it now
    drag(1.9F, 0.0F);
    BOOST_CHECK(!brush.cursor(*view).has_value());
    view->show(ViewPort::SHOW_FIGURE, false);
    drag(1.15F, 0.95F);
    BOOST_CHECK(!brush.cursor(*view).has_value());
}

/**
 * Escape puts the weights back, and is no command. An undo during a drag drops the stroke, and so
 * does any other change to the figure, which stays.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_is_cancelled_or_dropped, Bench) {
    choose("sleeve");
    const flat::Setup before = figure->setup();
    press(1.15F, 0.95F);
    BOOST_CHECK(figure->setup() != before);
    BOOST_CHECK(brush.cancel());
    BOOST_CHECK(figure->setup() == before);
    release(1.15F, 0.95F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    press(1.15F, 0.95F);
    release(1.15F, 0.95F);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
    press(0.85F, 0.95F);
    BOOST_CHECK_EQUAL(at(5, "root"), 0.5F);
    BOOST_REQUIRE(history->undo());
    drag(0.9F, 0.95F);
    BOOST_CHECK(!brush.dragging());
    release(0.85F, 0.95F);
    BOOST_CHECK(figure->setup() == before);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);

    press(1.15F, 0.95F);
    flat::Setup other = figure->setup();
    other.slots.back().colour = glm::vec4(0.5F);
    BOOST_REQUIRE(scene.setup(figure->id(), other).has_value());
    drag(0.85F, 0.95F);
    BOOST_CHECK(!brush.dragging());
    BOOST_CHECK(figure->setup() == other);
}

/**
 * Each kind of brush changes the weights as it does a mesh item's. A locked group is left alone, a
 * point stays within the limit, and a mirrored stroke paints the other side of the mesh.
 **/
BOOST_FIXTURE_TEST_CASE(the_settings_are_kept, Bench) {
    choose("sleeve");
    const auto stroke = [this](Brush::Kind kind, float x, float y) {
        set([kind](weight::Painting* painting) { painting->brush.kind = kind; });
        press(x, y);
        release(x, y);
    };
    stroke(Brush::Kind::Remove, 0.0F, 0.15F);
    BOOST_CHECK_EQUAL(at(1, "root"), 1.0F);     // the only group of a point gives nothing up
    stroke(Brush::Kind::Replace, 1.15F, 0.95F);
    BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
    // the point has moved with its new weights, to halfway between the joints' places for it
    stroke(Brush::Kind::Smooth, 1.5F, 0.41F);
    BOOST_CHECK_LT(at(4, "root"), 0.5F);
    BOOST_CHECK_GT(at(4, "root"), 0.0F);
    BOOST_REQUIRE(history->undo());
    stroke(Brush::Kind::Remove, 1.5F, 0.41F);
    BOOST_CHECK_EQUAL(at(4, "root"), 0.0F);
    while (history->undo()) {
    }

    const auto added = weight::Change::make({ .scene = held, .part = subject("sleeve") }, "add", [](v3d::brep::BRep* mesh) {
        return v3d::brep::weight::addGroup(*mesh, "cuff").transform([](v3d::brep::Index /*place*/) { return std::string("added"); });
    });
    BOOST_REQUIRE(added.has_value());
    (*added)->redo();
    shown->group = "cuff";
    set([](weight::Painting* painting) { painting->locked = { "root", "tail" }; });
    stroke(Brush::Kind::Add, 1.0F, 0.0F);
    BOOST_CHECK_EQUAL(at(2, "root"), 0.5F);
    BOOST_CHECK_EQUAL(at(2, "elbow"), 0.0F);
    BOOST_CHECK_EQUAL(at(2, "cuff"), 0.5F);
    BOOST_REQUIRE(history->undo());
    set([](weight::Painting* painting) {
        painting->locked.clear();
        painting->limit = 1;
        painting->brush.strength = 0.9F;
    });
    stroke(Brush::Kind::Add, 1.0F, 0.0F);
    BOOST_CHECK_EQUAL(at(2, "cuff"), 1.0F);
    BOOST_REQUIRE(history->undo());
    set([](weight::Painting* painting) {
        painting->limit.reset();
        painting->mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), 1.0F);
    });
    stroke(Brush::Kind::Add, 1.15F, 0.95F);
    BOOST_CHECK_EQUAL(at(4, "cuff"), 0.9F);
    BOOST_CHECK_EQUAL(at(0, "cuff"), 0.9F);
    BOOST_CHECK(refused.empty());
}

/**
 * A stroke on a linked mesh lies where that mesh is shown, and paints its source.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_paints_its_source, Bench) {
    // it stands on the elbow, but is bound as its source is, so the two are in one place
    done(figure::linkMesh(subject("sleeve"), nullptr, { .slot = "cover", .name = "coat" }));
    flat::Setup setup = figure->setup();
    std::ranges::find(setup.slots, "sleeve", &flat::Slot::name)->shows.clear();
    std::ranges::find(setup.slots, "cover", &flat::Slot::name)->shows = "coat";
    BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    choose("cover");
    BOOST_REQUIRE_EQUAL(wanting(), "");
    press(1.15F, 0.95F);
    release(1.15F, 0.95F);
    BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
    BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);

    // a script reaches the sleeve too, which no slot shows now
    for (const auto& [slot, region] : std::vector<std::pair<std::string, std::string>>{ { "cover", "coat" }, { "sleeve", "sleeve" } }) {
        const weight::Target target{ .scene = held, .part = figure::Change::Subject{ .scene = held, .figure = figure, .slot = slot, .region = region } };
        const auto shares = weight::stroked(target, brush.painting().brush, { { 0.85F, 0.95F, 0.0F } }, std::nullopt);
        BOOST_REQUIRE_MESSAGE(shares.has_value(), (shares ? std::string() : shares.error().reason));
        BOOST_CHECK((*shares)[5] == 1.0F && (*shares)[4] == 0.0F);
        BOOST_REQUIRE(target.painted().has_value());
        BOOST_CHECK_EQUAL(target.painted()->name(), "sleeve");
    }
}

/**
 * The brush paints the mesh of the one chosen slot, or the only mesh on what is selected. With
 * several to choose from it takes no press, and says to choose a slot.
 **/
BOOST_FIXTURE_TEST_CASE(one_mesh_is_chosen, Bench) {
    const glm::vec2 over = screen(1.15F, 0.95F);
    BOOST_CHECK_EQUAL(wanting(), "Select a mesh to paint");
    BOOST_CHECK(!brush.takes(over));
    root->selected(true);
    BOOST_CHECK_EQUAL(wanting(), "");
    BOOST_CHECK(brush.takes(over));
    BOOST_CHECK_EQUAL(brush.subject()->attachment().name, "sleeve");
    root->selected(false);
    figure->selected(true);
    BOOST_CHECK_EQUAL(wanting(), "");
    figure->selected(false);
    choose("cover");
    BOOST_CHECK_EQUAL(wanting(), "Choose a slot that shows a mesh to paint");
    choose("sleeve", true);
    BOOST_CHECK_EQUAL(wanting(), "Choose one slot to paint");
    BOOST_CHECK(!brush.takes(over));

    done(figure::makeMesh(subject("cover"), {}));
    slots->clear();
    BOOST_CHECK_EQUAL(wanting(), "Choose the slot of a mesh to paint");
    choose("cover");
    BOOST_CHECK_EQUAL(wanting(), "");
    BOOST_CHECK_EQUAL(brush.subject()->attachment().name, "cover");

    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = v3d::editor::test::arms(held);
    item->selected(true);
    BOOST_CHECK_EQUAL(wanting(), "Select a mesh or choose a slot to paint, and not both");
    slots->clear();
    BOOST_CHECK_EQUAL(wanting(), "");
    BOOST_CHECK(brush.subject()->mesh == item);
}

/**
 * A mesh is painted in the group its colours show. One without the chosen group is not coloured,
 * and a press on it says why it is not painted.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_that_cannot_begin_says_why, Bench) {
    choose("sleeve");
    const auto pressed = [this]() {
        press(1.15F, 0.95F);
        BOOST_CHECK(!brush.dragging());
        return refused.empty() ? std::string() : refused.back();
    };
    shown->group = "tail";
    BOOST_CHECK_EQUAL(pressed(), "paint weights: sleeve has no weight group called tail. Choose the one the views show");
    shown->group.clear();
    BOOST_CHECK_EQUAL(pressed(), "paint weights: sleeve has several weight groups. Choose the one the views show");
    done(figure::makeMesh(subject("cover"), {}));
    choose("cover");
    BOOST_CHECK_EQUAL(pressed(), "paint weights: cover has no weight group");
}

/**
 * A stroke leaves out the points that a weld holds to a mesh the figure does not show. It goes on
 * past them to the others. One that reaches no other point changes nothing, and names that mesh.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_leaves_out_held_points, Bench) {
    cuff();
    flat::Setup setup = figure->setup();
    std::ranges::find(setup.slots, "sleeve", &flat::Slot::name)->shows.clear();
    BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    choose("cuff");
    painted = "cuff";
    set([](weight::Painting* painting) { painting->brush.radius = 0.5F; });
    const flat::Setup before = figure->setup();

    press(2.0F, 0.0F);
    BOOST_CHECK(brush.dragging());
    BOOST_CHECK(figure->setup() == before);
    BOOST_CHECK(refused.empty());
    drag(3.0F, 0.0F);
    BOOST_CHECK_EQUAL(at(2, "root"), 0.5F);
    BOOST_CHECK_EQUAL(at(0, "root"), 0.0F);
    release(3.0F, 0.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 1U);
    BOOST_CHECK(refused.empty());
    BOOST_REQUIRE(history->undo());

    press(2.0F, 0.0F);
    release(2.0F, 0.0F);
    BOOST_CHECK_EQUAL(history->undoDepth(), 0U);
    BOOST_CHECK(figure->setup() == before);
    BOOST_REQUIRE_EQUAL(refused.size(), 1U);
    BOOST_CHECK_EQUAL(refused.back(), "paint weights: cuff is welded to sleeve of the slot sleeve, which weighs those points instead");

    const weight::Target target{ .scene = held, .part = subject("cuff") };
    const auto shares = weight::stroked(target, brush.painting().brush, { { 2.0F, 0.0F, 0.0F }, { 3.0F, 0.0F, 0.0F } }, std::nullopt);
    BOOST_REQUIRE(shares.has_value());
    weight::Painting painting = brush.painting();
    painting.group = "root";
    const weight::Change::Made made = weight::paint(target, painting, *shares);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL((*made)->said(), "painted 2 points of cuff in root. Left out 2 points that a weld holds, since sleeve of the slot sleeve weighs them");
}

/**
 * A stroke over the seam of a weld paints both meshes while it is drawn, and the same whichever of
 * them is chosen. It is one change. A mirrored stroke is matched over both.
 **/
BOOST_FIXTURE_TEST_CASE(a_stroke_paints_both_meshes_of_a_weld, Bench) {
    cuff();
    set([](weight::Painting* painting) { painting->brush.radius = 0.5F; });
    const flat::Setup before = figure->setup();
    std::vector<std::vector<float>> made;
    for (const bool mirror : { false, true }) {
        set([mirror](weight::Painting* painting) {
            painting->mirror.reset();
            if (mirror) {
                // the cuff stands at the root as the sleeve does, so one plane does for both
                painting->mirror.emplace().set(glm::vec3(1.0F, 0.0F, 0.0F), 1.5F);
            }
        });
        for (const std::string name : { "sleeve", "cuff" }) {
            BOOST_TEST_CONTEXT(name << " " << mirror) {
                choose(name);
                press(2.0F, 0.0F);
                BOOST_CHECK(brush.dragging());
                painted = "sleeve";
                BOOST_CHECK_EQUAL(at(4, "root"), 0.5F);
                BOOST_CHECK_EQUAL(at(2, "root"), mirror ? 1.0F : 0.5F);
                painted = "cuff";
                BOOST_CHECK_EQUAL(at(0, "root"), 0.5F);
                BOOST_CHECK_EQUAL(at(2, "root"), 0.0F);
                drag(3.0F, 0.0F);
                BOOST_CHECK_EQUAL(at(2, "root"), 0.5F);
                release(3.0F, 0.0F);
                BOOST_REQUIRE_EQUAL(history->undoDepth(), 1U);
                std::vector<float> all = weights();
                painted = "sleeve";
                const std::vector<float> over = weights();
                all.insert(all.end(), over.begin(), over.end());
                made.push_back(all);
                BOOST_REQUIRE(history->undo());
                BOOST_CHECK(figure->setup() == before);
            }
        }
        BOOST_TEST(made[made.size() - 2] == made.back(), boost::test_tools::per_element());
    }
    BOOST_CHECK(refused.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
