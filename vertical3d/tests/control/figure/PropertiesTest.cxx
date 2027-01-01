/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/tests/support/Look.h>
#include <vertical3d/tests/support/Pictures.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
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
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::command::figure::Change;
using v3d::editor::test::look;
namespace flat = v3d::editor::scene::item::flat;
using Written = v3d::ui::typeset::Written;

/**
 * A figure whose root holds the slots torso and arm, each with the image of its name, and the joint
 * hand. A properties editor of it is drawn into a region of 400 by 1500, ten pixels a character.
 * The project is a directory that is removed before and after the case.
 **/
struct Bench {
    /**
     * A slot, and one of its attachments or none, by their names.
     **/
    struct Choice {
        std::string slot;
        std::string attachment{};
    };

    /**
     * A name in a list, and the label of the list.
     **/
    struct Listed {
        std::string list;
        std::string name;
    };

    Bench() :
        project(boost::filesystem::temp_directory_path() / "v3d_figure_properties"),
        layer(v3d::ui::typeset::mono(&written)) {
        boost::filesystem::remove_all(project);
        v3d::editor::test::picture(project / "torso.png", glm::uvec2(100U, 200U));
        v3d::editor::test::picture(project / "arm.png", glm::uvec2(50U, 25U));
        document = boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project);
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        v3d::editor::scene::Scene& scene = *document->scene();
        figure = v3d::editor::scene::item::as<flat::Figure>(scene.named("Figure"));
        root = v3d::editor::scene::item::as<flat::Joint>(scene.named("root"));
        hand = boost::make_shared<flat::Joint>();
        hand->name("hand");
        scene.add(hand);
        BOOST_REQUIRE(scene.parent(hand->id(), root->id()));
        BOOST_REQUIRE(document->addImages(root, { "torso.png", "arm.png" }).has_value());
        scene.deselect();

        canvas.resize(glm::uvec2(800, 1600));
        editor = boost::make_shared<v3d::editor::control::PropertiesEditor>(document,
            [this](const v3d::editor::document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); });
        editor->slots(slots);
        editor->commands([this](const std::string& command) { ran.push_back(command); });
        frame({});
    }

    ~Bench() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    Change::Subject subject(const std::string& slot = {}, const std::string& region = {}) const {
        return { .scene = document->scene(), .figure = figure, .slot = slot, .region = region };
    }

    void done(const Change::Made& made) const {
        const v3d::editor::document::Outcome outcome = document->figure(made);
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
    }

    const flat::Slot& slot(const std::string& name) const {
        const auto found = std::ranges::find(figure->setup().slots, name, &flat::Slot::name);
        BOOST_REQUIRE_MESSAGE(found != figure->setup().slots.end(), name);
        return *found;
    }

    template <typename Shape>
    const Shape& shape(const std::string& name) const {
        const auto found = std::ranges::find(figure->setup().attachments, name, &flat::Attachment::name);
        BOOST_REQUIRE_MESSAGE(found != figure->setup().attachments.end(), name);
        return std::get<Shape>(found->shape);
    }

    /**
     * The pixels to a unit of the image file of a name.
     **/
    float pixels(const std::string& name) const {
        for (const auto& file : document->scene()->images()) {
            if (file->name == name) {
                return file->pixelsPerUnit;
            }
        }
        return 0.0F;
    }

    /**
     * Choose a slot, with one of its attachments or none.
     **/
    void choose(const Choice& choice) {
        const auto found = std::ranges::find(figure->setup().attachments, choice.attachment, &flat::Attachment::name);
        slots->click(document->scene().get(), { .slot = slot(choice.slot).id, .attachment = found == figure->setup().attachments.end() ? 0 : found->id }, false);
        frame({});
        frame({});
    }

    void select(const boost::shared_ptr<v3d::editor::scene::item::Item>& item) {
        document->scene()->deselect();
        slots->clear();
        item->selected(true);
        frame({});
        frame({});
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        layer.begin(&canvas, input);
        editor->draw(&layer, 1, glm::vec4(0.0F, 0.0F, 400.0F, 1500.0F));
        for (const std::size_t other : others) {
            editor->draw(&layer, other, glm::vec4(400.0F, 0.0F, 400.0F, 1500.0F));
        }
        layer.end();
    }

    bool wrote(const std::string& text) const {
        return std::ranges::find(written, text, &Written::text) != written.end();
    }

    /**
     * A point in the widget whose label starts with a text, the first after another text was drawn.
     **/
    glm::vec2 at(const std::string& label, const std::string& after = {}) const {
        auto from = after.empty() ? written.begin() : std::ranges::find(written, after, &Written::text);
        BOOST_REQUIRE_MESSAGE(from != written.end(), after);
        from = std::find_if(from, written.end(), [&label](const Written& each) { return each.text.starts_with(label); });
        BOOST_REQUIRE_MESSAGE(from != written.end(), label);
        return from->pen + glm::vec2(5.0F, -4.0F);
    }

    /**
     * Press at a point, move in steps, and let go, a frame for each.
     **/
    void drag(const glm::vec2& from, const std::vector<float>& steps, bool release = true) {
        v3d::ui::Immediate::Input input;
        input.cursor = from;
        frame(input);
        input.down = true;
        input.pressed = true;
        frame(input);
        input.pressed = false;
        for (const float step : steps) {
            input.cursor.x = from.x + step;
            frame(input);
        }
        if (release) {
            input.down = false;
            input.released = true;
            frame(input);
            frame({});
        }
    }

    /**
     * The steps of a drag that starts, and moves some way on.
     **/
    static std::vector<float> across() {
        return { 4.0F, 30.0F, 60.0F };
    }

    void click(const glm::vec2& point) {
        drag(point, {});
    }

    /**
     * Choose an item of a list, which is drawn over everything else.
     **/
    void pick(const Listed& listed) {
        click(at(listed.list));
        const auto found = std::find_if(written.rbegin(), written.rend(), [&listed](const Written& each) { return each.text == listed.name; });
        BOOST_REQUIRE_MESSAGE(found != written.rend(), listed.name);
        click(found->pen + glm::vec2(5.0F, -4.0F));
        frame({});
    }

    /**
     * Do something to the editor, and check that it is one change of a name that undo takes back.
     **/
    void one(const std::string& name, const std::function<void()>& act) {
        BOOST_TEST_CONTEXT(name) {
            const std::size_t depth = document->history()->undoDepth();
            const std::string before = look(*document->scene());
            said.clear();
            act();
            const std::string after = look(*document->scene());
            BOOST_CHECK(after != before);
            BOOST_REQUIRE_EQUAL(document->history()->undoDepth(), depth + 1);
            BOOST_CHECK_EQUAL(said.size(), 1U);
            BOOST_CHECK_EQUAL(document->history()->undo()->name(), name);
            BOOST_CHECK_EQUAL(look(*document->scene()), before);
            document->history()->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            frame({});
        }
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<flat::Figure> figure;
    boost::shared_ptr<flat::Joint> root;
    boost::shared_ptr<flat::Joint> hand;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots = boost::make_shared<v3d::editor::selection::ChosenSlots>();
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;      /**< what each change reported **/
    std::vector<std::string> ran;       /**< the commands the editor ran by name **/
    std::vector<std::size_t> others;    /**< other properties editors that are drawn **/
    v3d::ui::Immediate layer;
    boost::shared_ptr<v3d::editor::control::PropertiesEditor> editor;
};

BOOST_AUTO_TEST_SUITE(figure_properties_test)

/**
 * A 2D joint shows its rest, its length and what it inherits. A drag of each is one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_shows_its_rest, Bench) {
    select(hand);
    BOOST_CHECK(!wrote("Slot"));
    const auto resting = [this](const std::string& name, const std::function<void()>& act) {
        const std::size_t depth = document->history()->undoDepth();
        const flat::Pose before = hand->pose();
        const float length = hand->length();
        act();
        BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
        const flat::Pose moved = hand->pose();
        const float reached = hand->length();
        BOOST_CHECK(moved != before || reached != length);
        BOOST_CHECK(moved.own == before.own);
        BOOST_CHECK_EQUAL(document->history()->undo()->name(), name);
        BOOST_CHECK(hand->pose() == before);
        BOOST_CHECK_EQUAL(hand->length(), length);
        document->history()->redo();
        BOOST_CHECK(hand->pose() == moved);
        BOOST_CHECK_EQUAL(hand->length(), reached);
        frame({});
    };
    resting("edit rest", [this]() { drag(at("X", "Rest Translation"), across()); });
    BOOST_CHECK_GT(hand->pose().rest.translation.x, 0.3F);
    BOOST_CHECK_EQUAL(hand->pose().rest.translation.y, 0.0F);
    resting("edit rest", [this]() { drag(at("Angle", "Rest Rotation"), across()); });
    resting("edit rest", [this]() { drag(at("Y", "Rest Scale"), across()); });
    resting("edit rest", [this]() { drag(at("X", "Rest Shear"), across()); });
    BOOST_CHECK_GT(hand->pose().rest.shear.x, 10.0F);
    BOOST_CHECK_GT(hand->pose().rest.translation.x, 0.3F);
    resting("length", [this]() { drag(at("Length", "Bone"), across()); });
    BOOST_CHECK_GT(hand->length(), 1.3F);

    pick({ .list = "Inherits", .name = "No Rotation or Reflection" });
    BOOST_CHECK(hand->pose().inherit == flat::Inherit::NoRotationOrReflection);
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "inherit");
}

/**
 * A length below 0 and a rest scaled to nothing are not taken, and the last value that was is kept.
 **/
BOOST_FIXTURE_TEST_CASE(a_value_that_is_not_valid_is_not_taken, Bench) {
    select(hand);
    const std::size_t depth = document->history()->undoDepth();
    drag(at("Length", "Bone"), { -4.0F, -50.0F, -300.0F });
    BOOST_CHECK_LT(hand->length(), 0.6F);
    BOOST_CHECK_GT(hand->length(), 0.4F);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);

    select(figure);
    drag(at("torso", "Pixels per Unit"), { -4.0F, -50.0F, -300.0F });
    BOOST_CHECK_GT(pixels("torso"), 40.0F);
    BOOST_CHECK_LT(pixels("torso"), 60.0F);
}

/**
 * A figure shows the skin it wears, whether the scene's lights light it, and the pixels to a unit
 * of each image it shows. The regions of an image keep their size.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_shows_its_skin_and_its_images, Bench) {
    done(v3d::editor::command::figure::addSkin(subject(), "coat"));
    select(figure);
    BOOST_CHECK(wrote("default"));
    one("wear skin", [this]() { pick({ .list = "Skin", .name = "coat" }); });
    BOOST_CHECK_EQUAL(figure->setup().shown().name, "coat");
    BOOST_CHECK(!figure->lit());
    one("light figure", [this]() { click(at("Lit by the Scene")); });
    BOOST_CHECK(figure->lit());
    const glm::vec2 size = shape<flat::Region>("torso").size;
    one("pixels per unit", [this]() { drag(at("torso", "Pixels per Unit"), across()); });
    BOOST_CHECK_GT(pixels("torso"), 130.0F);
    BOOST_CHECK_EQUAL(pixels("arm"), 100.0F);
    BOOST_CHECK(shape<flat::Region>("torso").size == size);
}

/**
 * The chosen slot is shown above its joint, and each control of it makes the change a command
 * makes.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_changed, Bench) {
    choose({ .slot = "torso" });
    BOOST_CHECK(wrote("Slot"));
    BOOST_CHECK(wrote("Region"));
    BOOST_CHECK(wrote("Rest"));
    one("move slot", [this]() { pick({ .list = "Joint", .name = "hand" }); });
    BOOST_CHECK_EQUAL(slot("torso").joint, hand->documentId());
    // the slot goes with its joint, which is another now
    choose({ .slot = "torso" });
    one("blend slot", [this]() { pick({ .list = "Blend", .name = "Multiply" }); });
    BOOST_CHECK(slot("torso").blend == flat::Blend::Multiply);
    one("show in slot", [this]() { pick({ .list = "Shows", .name = "Nothing" }); });
    BOOST_CHECK_EQUAL(slot("torso").shows, "");
    one("show in slot", [this]() { pick({ .list = "Shows", .name = "torso" }); });
    one("dark color", [this]() { click(at("Two-Colour Tint")); });
    BOOST_CHECK(slot("torso").dark == glm::vec3(0.0F));
    BOOST_CHECK(wrote("Dark Colour"));
    one("dark color", [this]() { click(at("Two-Colour Tint")); });
    BOOST_CHECK(!slot("torso").dark);

    // a press on the track sets the alpha, and the drag goes on from there
    one("color slot", [this]() { drag(at("Alpha"), { 40.0F, 80.0F }); });
    BOOST_CHECK_LT(slot("torso").colour.a, 0.5F);
    BOOST_CHECK(glm::vec3(slot("torso").colour) == glm::vec3(1.0F));

    // the second editor shows the same slot, and does not end a drag in the first
    others = { 2 };
    one("color slot", [this]() { drag(at("Alpha"), { 100.0F, 200.0F }); });
}

/**
 * A slot's colour is picked, and a drag in the picker is one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_colour_is_picked, Bench) {
    choose({ .slot = "arm" });
    click(at("Colour"));
    BOOST_REQUIRE(wrote("G"));
    one("color slot", [this]() { drag(at("G"), { -4.0F, -30.0F, -60.0F }); });
    BOOST_CHECK_LT(slot("arm").colour.g, 0.9F);
    BOOST_CHECK_EQUAL(slot("arm").colour.r, 1.0F);
    BOOST_CHECK_EQUAL(slot("arm").colour.a, 1.0F);
}

/**
 * A region's numbers, its colour and its images are changed. Its size is taken from its image at
 * the pixels to a unit the image has.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_changed, Bench) {
    choose({ .slot = "torso" });
    one("place region", [this]() { drag(at("X", "Region"), across()); });
    BOOST_CHECK_GT(shape<flat::Region>("torso").translation.x, 0.3F);
    one("place region", [this]() { drag(at("Angle", "Region"), across()); });
    one("place region", [this]() { drag(at("Y", "Size"), across()); });
    BOOST_CHECK_GT(shape<flat::Region>("torso").size.y, 2.3F);
    BOOST_CHECK_EQUAL(shape<flat::Region>("torso").size.x, 1.0F);
    BOOST_CHECK_GT(shape<flat::Region>("torso").translation.x, 0.3F);
    one("color region", [this]() { drag(at("Alpha", "Size"), { 40.0F }); });
    BOOST_CHECK_LT(shape<flat::Region>("torso").colour.a, 0.5F);
    BOOST_CHECK(wrote("torso.png"));
    BOOST_CHECK(wrote("100 x 200 pixels"));

    one("pixels per unit", [this]() { drag(at("Pixels per Unit", "Images"), { 4.0F, 104.0F }); });
    const float scale = pixels("torso");
    BOOST_CHECK_GT(scale, 150.0F);
    one("region images", [this]() { click(at("Take Image Size")); });
    BOOST_CHECK(shape<flat::Region>("torso").size == glm::vec2(100.0F, 200.0F) / scale);

    click(at("Choose Images"));
    BOOST_TEST((ran == std::vector<std::string>{ "region::choose_images" }), boost::test_tools::per_element());
    BOOST_REQUIRE(document->showImages(subject("torso", "torso"), { .files = { "torso.png", "arm.png" } }).has_value());
    frame({});
    one("region images", [this]() { click(at("arm", "Images")); });
    BOOST_CHECK_EQUAL(shape<flat::Region>("torso").shown, 1U);
}

/**
 * A clip's end slot and side, a point's place and a path's choices are each changed. An attachment
 * chosen with its slot is the one shown.
 **/
BOOST_FIXTURE_TEST_CASE(what_has_no_image_is_changed, Bench) {
    namespace command = v3d::editor::command::figure;
    const std::vector<glm::vec2> triangle{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } };
    done(command::addClip(subject("torso"), { .points = triangle }, {}, "mask"));
    done(command::addPoint(subject("torso"), glm::vec2(1.0F, 0.0F), 0.0F, "grip"));
    done(command::addPath(subject("torso"), { .points = triangle }, {}, "track"));
    done(command::addBox(subject("torso"), { .points = triangle }, "hit"));
    choose({ .slot = "torso" });
    BOOST_CHECK(wrote("Region"));
    choose({ .slot = "torso", .attachment = "mask" });
    BOOST_CHECK(wrote("Clip"));
    BOOST_CHECK(!wrote("Region"));
    one("end clip", [this]() { pick({ .list = "Ends At", .name = "arm" }); });
    BOOST_CHECK_EQUAL(shape<flat::outline::Clipping>("mask").end, slot("arm").id);
    one("end clip", [this]() { pick({ .list = "Ends At", .name = "Front of the figure" }); });
    BOOST_CHECK_EQUAL(shape<flat::outline::Clipping>("mask").end, 0);
    one("end clip", [this]() { pick({ .list = "Keeps", .name = "Outside" }); });
    BOOST_CHECK(shape<flat::outline::Clipping>("mask").outside);

    choose({ .slot = "torso", .attachment = "grip" });
    one("place region", [this]() { drag(at("Y", "Point"), across()); });
    BOOST_CHECK_GT(shape<flat::outline::Point>("grip").translation.y, 0.3F);
    BOOST_CHECK_EQUAL(shape<flat::outline::Point>("grip").translation.x, 1.0F);

    choose({ .slot = "torso", .attachment = "track" });
    one("change path", [this]() { click(at("Closed")); });
    BOOST_CHECK(shape<flat::outline::Path>("track").curve.closed);
    one("change path", [this]() { click(at("Constant Speed")); });
    BOOST_CHECK(!shape<flat::outline::Path>("track").constantSpeed);

    choose({ .slot = "torso", .attachment = "hit" });
    BOOST_CHECK(wrote("Bounding box"));
    BOOST_CHECK(wrote("Points 3"));
}

/**
 * A mesh and one linked to it each have a colour and images of their own.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_changed, Bench) {
    namespace command = v3d::editor::command::figure;
    done(command::makeMesh(subject("arm", "arm"), {}));
    BOOST_REQUIRE(document->linkMesh(subject("arm", "arm"), { .slot = "arm", .name = "glove" }, { "torso.png" }).has_value());
    choose({ .slot = "arm", .attachment = "arm" });
    BOOST_CHECK(wrote("Points 4"));
    BOOST_CHECK(!wrote("Take Image Size"));
    one("color region", [this]() { drag(at("Alpha", "Mesh"), { 40.0F }); });
    choose({ .slot = "arm", .attachment = "glove" });
    BOOST_CHECK(wrote("Linked mesh"));
    BOOST_CHECK(wrote("Shape of arm"));
    BOOST_CHECK(wrote("torso.png"));
    one("color region", [this]() { drag(at("Alpha", "Linked mesh"), { 40.0F }); });
}

/**
 * A region is traced with the settings of its row, and so is a mesh. The settings are not changes,
 * and are those the menus and the tools have.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_and_a_mesh_are_traced, Bench) {
    const boost::shared_ptr<v3d::editor::tool::MeshSettings> settings = boost::make_shared<v3d::editor::tool::MeshSettings>();
    editor->meshes(settings);
    const auto& tracing = settings->tracing;
    choose({ .slot = "torso" });
    const std::size_t depth = document->history()->undoDepth();
    drag(at("Threshold", "Trace"), { 4.0F, 60.0F });
    BOOST_CHECK_GT(tracing.outline.threshold, 0.0F);
    settings->tracing.outline.threshold = 0.0F;
    drag(at("Tolerance", "Trace"), { 4.0F, 60.0F });
    BOOST_CHECK_GT(tracing.outline.tolerance, 2.3F);
    drag(at("Padding", "Trace"), { 4.0F, 60.0F });
    BOOST_CHECK_GT(tracing.outline.padding, 1);
    drag(at("Speck", "Trace"), { 4.0F, 60.0F });
    BOOST_CHECK_GT(tracing.outline.speck, 16U);
    BOOST_CHECK(!wrote("Spacing"));
    click(at("Points Inside", "Trace"));
    BOOST_REQUIRE(tracing.spacing.has_value());
    const float before = *tracing.spacing;
    drag(at("Spacing", "Trace"), { 4.0F, 60.0F });
    BOOST_CHECK_GT(*tracing.spacing, before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    settings->tracing = {};
    frame({});
    one("trace", [this]() { click(at("Trace Image")); });
    const std::size_t outline = shape<flat::Mesh>("torso").geometry->vertexCount();
    BOOST_CHECK(wrote("Mesh"));
    settings->tracing.spacing = 0.25F;
    frame({});
    one("trace", [this]() { click(at("Trace Image")); });
    BOOST_CHECK_GT(shape<flat::Mesh>("torso").geometry->vertexCount(), outline);
}

/**
 * A mesh says whether its image stays, for the drags that follow, and is linked to in the slot that
 * is chosen.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_linked_from_its_rows, Bench) {
    namespace command = v3d::editor::command::figure;
    const boost::shared_ptr<v3d::editor::tool::MeshSettings> settings = boost::make_shared<v3d::editor::tool::MeshSettings>();
    editor->meshes(settings);
    done(command::makeMesh(subject("arm", "arm"), {}));
    choose({ .slot = "arm" });
    click(at("Image Stays"));
    BOOST_CHECK(settings->imageStays);
    click(at("Image Stays"));
    BOOST_CHECK(!settings->imageStays);
    one("link mesh", [this]() { pick({ .list = "Link Mesh To", .name = "torso" }); });
    const flat::Attachment& linked = figure->setup().attachments.back();
    BOOST_CHECK_EQUAL(linked.slot, slot("torso").id);
    BOOST_CHECK(std::holds_alternative<flat::LinkedMesh>(linked.shape));
}

/**
 * A mesh is welded to another from a list, and its rows then have the weld. A drag changes how far
 * the weld reaches, and a button takes it away.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_welded_from_its_rows, Bench) {
    namespace command = v3d::editor::command::figure;
    done(command::makeMesh(subject("arm", "arm"), {}));
    choose({ .slot = "arm" });
    BOOST_CHECK(!wrote("Weld To"));
    done(command::makeMesh(subject("torso", "torso"), {}));
    for (const std::string name : { "arm", "torso" }) {
        done(command::bindRegion(subject(name, name), {}));
    }
    choose({ .slot = "arm" });
    BOOST_CHECK(!wrote("Unweld"));
    one("weld", [this]() { pick({ .list = "Weld To", .name = "torso of the slot torso" }); });
    BOOST_REQUIRE_EQUAL(shape<flat::Mesh>("arm").welds.size(), 1U);
    const float reach = shape<flat::Mesh>("arm").welds.front().distance;
    BOOST_CHECK(wrote("Welded to torso of the slot torso"));
    // there is no other mesh to weld it to
    BOOST_CHECK(!wrote("Weld To"));
    one("weld", [this]() { drag(at("Distance", "Welded to torso of the slot torso"), across()); });
    BOOST_CHECK_CLOSE(shape<flat::Mesh>("arm").welds.front().distance, reach + 0.06F, 10.0F);
    one("unweld", [this]() { click(at("Unweld")); });
    BOOST_CHECK(shape<flat::Mesh>("arm").welds.empty());
    BOOST_CHECK(wrote("Weld To"));
}

/**
 * A name is typed, and is one change when the typing ends.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_and_a_region_are_named, Bench) {
    choose({ .slot = "torso" });
    const auto type = [this](const std::string& after) {
        click(at("Name", after));
        BOOST_REQUIRE(layer.typing());
        layer.press("end");
        BOOST_CHECK(layer.typed("s"));
        layer.press("return");
        frame({});
        frame({});
    };
    one("rename slot", [&type]() { type("Slot"); });
    BOOST_CHECK_EQUAL(slot("torsos").shows, "torso");
    one("rename region", [&type]() { type("Region"); });
    BOOST_CHECK_EQUAL(slot("torsos").shows, "torsos");
}

/**
 * A drag is written as it happens, and is recorded when another slot is chosen before it ends. One
 * that ends where it began is no change. One under way when the history is cleared is dropped.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_is_one_change, Bench) {
    choose({ .slot = "torso" });
    const std::size_t depth = document->history()->undoDepth();
    drag(at("X", "Region"), across(), false);
    BOOST_CHECK_GT(shape<flat::Region>("torso").translation.x, 0.3F);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    choose({ .slot = "arm" });
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    document->history()->undo();
    BOOST_CHECK_EQUAL(shape<flat::Region>("torso").translation.x, 0.0F);

    frame({});
    drag(at("X", "Region"), { 4.0F, 40.0F, 0.0F });
    BOOST_CHECK_EQUAL(shape<flat::Region>("arm").translation.x, 0.0F);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    drag(at("X", "Region"), across(), false);
    document->history()->clear();
    frame({});
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);

    // an editor that closes ends the drag in it
    drag(at("X", "Region"), across(), false);
    editor->forget(1);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
}

/**
 * With several slots of one joint chosen, the editor says how many and shows none of them.
 **/
BOOST_FIXTURE_TEST_CASE(several_slots_are_counted, Bench) {
    choose({ .slot = "torso" });
    slots->click(document->scene().get(), { .slot = slot("arm").id }, true);
    frame({});
    frame({});
    BOOST_CHECK(wrote("2 slots are chosen"));
    BOOST_CHECK(!wrote("Slot"));
    BOOST_CHECK(wrote("Transform"));
}

/**
 * A region of a painted file shows its layer, and says when the file has none for it. A layer is
 * picked for a part from a list, or taken from it. An image that is no layer shows none of this.
 **/
BOOST_FIXTURE_TEST_CASE(a_part_shows_its_layer, Bench) {
    choose({ .slot = "torso" });
    BOOST_CHECK(!wrote("Layer"));
    BOOST_CHECK(!wrote("Read Again"));
    const boost::filesystem::path data(V3D_PAINTED_DATA);
    boost::filesystem::copy_file(data / "painted.psd", project / "cat.psd");
    BOOST_REQUIRE(document->createFigureFrom("cat.psd", "Cat", 12.0F).has_value());
    figure = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Cat"));
    boost::filesystem::copy_file(data / "repainted.psd", project / "cat.psd", boost::filesystem::copy_options::overwrite_existing);
    choose({ .slot = "Hat", .attachment = "Hat" });
    BOOST_CHECK(wrote("Layer"));
    BOOST_CHECK(!wrote("Missing"));
    one("read image again", [this]() { click(at("Read Again")); });
    BOOST_CHECK(wrote("Hat (missing)"));
    BOOST_CHECK(wrote("Missing"));
    BOOST_CHECK(wrote("The painted file has no layer Hat"));
    one("match layer", [this]() { pick({ .list = "Layer", .name = "Scarf" }); });
    BOOST_CHECK(!wrote("Missing"));
    BOOST_CHECK(wrote("Scarf (Hat)"));
    one("split layer", [this]() { pick({ .list = "Layer", .name = "Not This Part" }); });
    BOOST_CHECK(wrote("Missing"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
