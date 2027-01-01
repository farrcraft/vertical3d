/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/control/rig/Pane.h>
#include <vertical3d/tests/support/Pictures.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::view::weight::Shown;
using Names = std::vector<std::string>;
using Points = std::vector<v3d::brep::Index>;

/**
 * The properties of a figure with the slots sleeve and cuff on its root, with the brush of an
 * editor.
 *
 * The sleeve is a mesh of six points in two squares, along x from 0 to 2. It is bound to the root
 * and to the joint elbow in its middle, and every point follows the root alone. The cuff is a
 * region. The sleeve's slot is chosen.
 **/
struct Bench : v3d::editor::test::Pane {
    /** A slot, and one of its attachments or none, by their names. **/
    struct Choice final {
        std::string slot;
        std::string with{};
    };

    Bench() :
        Pane("v3d_figure_weight_sections"),
        project(boost::filesystem::temp_directory_path() / "v3d_figure_weight_sections"),
        slots(boost::make_shared<v3d::editor::selection::ChosenSlots>()),
        shown(boost::make_shared<Shown>()),
        brush(boost::make_shared<v3d::editor::tool::WeightBrush>(v3d::editor::tool::WeightBrush::Parts{ .scene = document->scene(),
            .commands = document->history(), .shown = shown, .refuse = [](const std::string& /*reason*/) {} })) {
        v3d::editor::test::picture(project / "sleeve.png", glm::uvec2(64U, 32U));
        v3d::editor::test::picture(project / "cuff.png", glm::uvec2(64U, 32U));
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        v3d::editor::scene::Scene& scene = *document->scene();
        doll = v3d::editor::scene::item::as<flat::Figure>(scene.named("Figure"));
        root = v3d::editor::scene::item::as<flat::Joint>(scene.named("root"));
        elbow = boost::make_shared<flat::Joint>();
        elbow->name("elbow");
        scene.add(elbow);
        BOOST_REQUIRE(scene.parent(elbow->id(), root->id()));
        root->length(1.0F);
        elbow->length(1.0F);
        elbow->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        BOOST_REQUIRE(document->addImages(root, { "sleeve.png", "cuff.png" }).has_value());
        strip("sleeve", 0.0F);
        done(figure::weighRegion(subject("sleeve"), { .points = { 0, 1, 2, 3, 4, 5 }, .joint = root, .weight = 1.0F }));
        editor.slots(slots);
        editor.weights(shown, brush);
        look = [this]() { return written_(); };
        choose({ .slot = "sleeve" });
    }

    ~Bench() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    figure::Change::Subject subject(const std::string& slot) const {
        return { .scene = document->scene(), .figure = doll, .slot = slot, .region = slot };
    }

    void done(const figure::Change::Made& made) const {
        const v3d::editor::document::Outcome outcome = document->figure(made);
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
    }

    /** Make a slot's region a mesh of two squares from a place along x, bound to both joints. **/
    void strip(const std::string& slot, float from) const {
        figure::Tracing shape;
        for (const float along : { 0.0F, 1.0F, 2.0F }) {
            shape.points.emplace_back(from + along, -0.2F);
            shape.points.emplace_back(from + along, 0.2F);
        }
        shape.triangles = { 0, 2, 3, 0, 3, 1, 2, 4, 5, 2, 5, 3 };
        done(figure::makeMesh(subject(slot), shape));
        done(figure::bindRegion(subject(slot), { root, elbow }));
    }

    const flat::Attachment& attachment(const std::string& name) const {
        const auto found = std::ranges::find(doll->setup().attachments, name, &flat::Attachment::name);
        BOOST_REQUIRE_MESSAGE(found != doll->setup().attachments.end(), name);
        return *found;
    }

    const flat::Mesh& mesh(const std::string& name) const {
        return std::get<flat::Mesh>(attachment(name).shape);
    }

    float weight(const std::string& name, v3d::brep::Index point, const std::string& group) const {
        const std::optional<v3d::brep::Index> place = v3d::brep::weight::groupNamed(*mesh(name).geometry, group);
        BOOST_REQUIRE_MESSAGE(place.has_value(), group);
        return v3d::brep::weight::weightOf(*mesh(name).geometry, point, *place);
    }

    /** Choose a slot, or one of its attachments with it, as a click on a row does. **/
    void choose(const Choice& choice) {
        const auto found = std::ranges::find(doll->setup().slots, choice.slot, &flat::Slot::name);
        BOOST_REQUIRE(found != doll->setup().slots.end());
        slots->click(document->scene().get(), { .slot = found->id, .attachment = choice.with.empty() ? 0 : attachment(choice.with).id }, false);
        frame({});
        frame({});
    }

    /** Have some points of a mesh be the ones selected. **/
    void select(const std::string& name, const Points& points) {
        const flat::Setup& setup = doll->setup();
        const v3d::brep::Index first = flat::outline::firstPoint(setup, static_cast<std::size_t>(&attachment(name) - setup.attachments.data()));
        document->scene()->components().clear();
        for (const v3d::brep::Index point : points) {
            document->scene()->components().select(doll->id(), v3d::editor::scene::item::Component::Vertex, first + point, true);
        }
        frame({});
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots;
    boost::shared_ptr<Shown> shown;
    boost::shared_ptr<v3d::editor::tool::WeightBrush> brush;
    boost::shared_ptr<flat::Figure> doll;
    boost::shared_ptr<flat::Joint> root;
    boost::shared_ptr<flat::Joint> elbow;

 private:
    /** The groups of each mesh, the joints that follow them and the weights of its points. **/
    std::string written_() const {
        std::ostringstream made;
        for (const flat::Attachment& each : doll->setup().attachments) {
            const auto* const held = std::get_if<flat::Mesh>(&each.shape);
            if (held == nullptr) {
                continue;
            }
            for (const flat::Mesh::Bind& bind : held->binds) {
                made << bind.group << " follows " << bind.joint << ", ";
            }
            for (const std::string& group : held->geometry->groups()) {
                made << group << ":";
                for (v3d::brep::Index point = 0; point < held->geometry->vertexCount(); point++) {
                    made << " " << weight(each.name, point, group);
                }
                made << "; ";
            }
        }
        return made.str();
    }
};

BOOST_AUTO_TEST_SUITE(figure_weight_sections_test)

/**
 * The elbow of a sleeve is weighed with the panel alone. Make Weights weighs every point by the
 * joints, and then the numbers of the two points at the elbow share them between both. Each is one
 * change, and the other points keep their weights.
 **/
BOOST_FIXTURE_TEST_CASE(an_elbow_is_weighed, Bench) {
    BOOST_CHECK(wrote("No point is selected"));
    one("weigh by joints", [this]() { click(at("Make Weights", "Weight Groups")); });
    BOOST_CHECK_GT(weight("sleeve", 0, "root"), 0.9F);
    BOOST_CHECK_GT(weight("sleeve", 4, "elbow"), 0.9F);
    const float end = weight("sleeve", 4, "elbow");

    select("sleeve", { 2, 3 });
    BOOST_CHECK(wrote("2 points"));
    one("set weights", [this]() { drag(at("root", "Point Weights"), { 10.0F, 30.0F }); });
    BOOST_CHECK_CLOSE(weight("sleeve", 2, "root"), 0.8F, 0.01F);
    one("set weights", [this]() { drag(at("elbow", "Point Weights"), { 10.0F, 50.0F }); });
    for (const v3d::brep::Index point : { 2U, 3U }) {
        BOOST_CHECK_CLOSE(weight("sleeve", point, "elbow"), 0.7F, 0.01F);
        BOOST_CHECK_CLOSE(weight("sleeve", point, "root"), 0.3F, 0.01F);
    }
    BOOST_CHECK_EQUAL(weight("sleeve", 4, "elbow"), end);
}

/**
 * With points selected, Make Weights weighs those alone.
 **/
BOOST_FIXTURE_TEST_CASE(the_selected_points_are_weighed_again, Bench) {
    select("sleeve", { 4, 5 });
    one("weigh by joints", [this]() { click(at("Make Weights", "Weight Groups")); });
    BOOST_CHECK_GT(weight("sleeve", 4, "elbow"), 0.9F);
    BOOST_CHECK_EQUAL(weight("sleeve", 2, "elbow"), 0.0F);
}

/**
 * Each group names the joint it follows, or None. A click on one chooses it, which the views show
 * the mesh by. A mesh that does not have the chosen group has none chosen, since no view colours
 * it.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_names_its_joint_and_is_chosen, Bench) {
    elbow->name("Left Elbow");
    frame({});
    BOOST_CHECK(wrote("root (root)"));
    BOOST_CHECK(wrote("elbow (Left Elbow)"));
    BOOST_CHECK(!wrote("Remove Group"));
    click(at("elbow (", "Weight Groups"));
    BOOST_CHECK_EQUAL(shown->group, "elbow");
    BOOST_CHECK(shown->ofFigure(*mesh("sleeve").geometry) == v3d::brep::weight::groupNamed(*mesh("sleeve").geometry, "elbow"));
    BOOST_CHECK(wrote("Remove Group"));
    one("remove weight group", [this]() { click(at("Remove Group", "Weight Groups")); });
    BOOST_CHECK_EQUAL(mesh("sleeve").binds.size(), 1U);
    BOOST_CHECK_EQUAL(shown->group, "root");
    shown->group = "elbow";
    frame({});
    BOOST_CHECK(!wrote("Remove Group"));

    done(figure::unbindRegion(subject("sleeve")));
    frame({});
    BOOST_CHECK(wrote("root (None)"));
    BOOST_CHECK(wrote("The mesh is bound to no joint"));
    BOOST_CHECK(!wrote("Make Weights"));
}

/**
 * A group is added and named as a mesh item's is. The joint follows its group under the new name,
 * and the choice and the lock go along.
 **/
BOOST_FIXTURE_TEST_CASE(groups_are_added_and_named, Bench) {
    one("add weight group", [this]() { click(at("Add Group", "Weight Groups")); });
    BOOST_CHECK_EQUAL(shown->group, "Group");
    BOOST_CHECK(wrote("Group (None)"));
    click(at("elbow (", "Weight Groups"));
    click(end("elbow (", "Weight Groups"));
    one("rename weight group", [this]() {
        click(at("Name", "Weight Groups"));
        BOOST_REQUIRE(layer.typing());
        layer.press("end");
        BOOST_CHECK(layer.typed("x"));
        layer.press("return");
        frame({});
        frame({});
    });
    BOOST_CHECK(wrote("elbowx (elbow)"));
    BOOST_CHECK_EQUAL(shown->group, "elbowx");
    BOOST_TEST(brush->painting().locked == Names{ "elbowx" }, boost::test_tools::per_element());
}

/**
 * A lock set here is the brush's. It holds for the numbers, and for Make Weights.
 **/
BOOST_FIXTURE_TEST_CASE(a_locked_group_keeps_its_weights, Bench) {
    select("sleeve", { 2, 3 });
    click(at("elbow (", "Weight Groups"));
    one("set weights", [this]() { drag(at("elbow", "Point Weights"), { 10.0F, 25.0F }); });
    click(end("elbow (", "Weight Groups"));
    BOOST_TEST(brush->painting().locked == Names{ "elbow" }, boost::test_tools::per_element());
    const std::string before = look();
    drag(at("elbow", "Point Weights"), { 10.0F, 25.0F });
    BOOST_CHECK_EQUAL(look(), before);
    const float held = weight("sleeve", 2, "elbow");
    select("sleeve", {});
    click(at("Make Weights", "Weight Groups"));
    BOOST_CHECK_EQUAL(weight("sleeve", 2, "elbow"), held);
    BOOST_CHECK_EQUAL(weight("sleeve", 4, "elbow"), 0.0F);
    click(end("elbow (", "Weight Groups"));
    one("weigh by joints", [this]() { click(at("Make Weights", "Weight Groups")); });
    BOOST_CHECK_GT(weight("sleeve", 4, "elbow"), 0.9F);
}

/**
 * The points a weld holds are left out of the numbers, and the panel names the mesh that weighs
 * them. With a point no weld holds beside them, a drag starts at its weight and changes it alone.
 **/
BOOST_FIXTURE_TEST_CASE(a_held_point_is_left_to_its_source, Bench) {
    strip("cuff", 2.0F);
    done(figure::weighRegion(subject("cuff"), { .points = { 2, 3, 4, 5 }, .joint = root, .weight = 0.5F }));
    done(figure::mesh::weld(subject("cuff"), { .slot = "sleeve", .region = "sleeve" }, {}));
    BOOST_REQUIRE_EQUAL(weight("cuff", 0, "root"), 1.0F);
    choose({ .slot = "cuff" });
    select("cuff", { 0, 1 });
    BOOST_CHECK(wrote("2 points"));
    BOOST_CHECK(wrote("cuff is welded to sleeve"));
    const std::string before = look();
    drag(at("root", "Point Weights"), { -10.0F, -40.0F });
    BOOST_CHECK_EQUAL(look(), before);

    select("cuff", { 0, 2 });
    BOOST_CHECK(wrote("Left out 1 point"));
    one("set weights", [this]() { drag(at("elbow", "Point Weights"), { -10.0F, -20.0F }); });
    BOOST_CHECK(said.back().ends_with("Left out 1 point that a weld holds, since sleeve of the slot sleeve weighs it"));
    BOOST_CHECK_EQUAL(weight("cuff", 0, "root"), 1.0F);
    BOOST_CHECK_CLOSE(weight("cuff", 2, "elbow"), 0.3F, 0.01F);
}

/**
 * A linked mesh names its source, and has none of the rows. Neither has a region.
 *
 * Passes before the change: no mesh of a figure had the rows.
 **/
BOOST_FIXTURE_TEST_CASE(a_linked_mesh_has_no_rows, Bench) {
    BOOST_REQUIRE(document->linkMesh(subject("sleeve"), { .slot = "cuff", .name = "glove" }, {}).has_value());
    choose({ .slot = "cuff", .with = "glove" });
    BOOST_CHECK(wrote("Shape of sleeve"));
    for (const char* const heading : { "Weight Groups", "Point Weights", "Weight Brush" }) {
        BOOST_CHECK(!wrote(heading));
    }
    choose({ .slot = "cuff", .with = "cuff" });
    BOOST_CHECK(wrote("Region"));
    BOOST_CHECK(!wrote("Weight Groups"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
