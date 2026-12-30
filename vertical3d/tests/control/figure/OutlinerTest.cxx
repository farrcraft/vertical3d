/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::command::figure::Change;
using v3d::editor::control::Outliner;
namespace flat = v3d::editor::scene::item::flat;
using Written = v3d::ui::typeset::Written;

/**
 * A figure whose root holds the slots back and front and the joint arm, and a second skin. The slot
 * back can show a point called grip or one called hold, and shows grip. An outliner of it is drawn
 * into a region of 300 by 500, ten pixels a character.
 **/
struct Bench {
    Bench() :
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_outliner_figure")),
        layer(v3d::ui::typeset::mono(&written)) {
        namespace command = v3d::editor::command::figure;
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        v3d::editor::scene::Scene& scene = *document->scene();
        figure = v3d::editor::scene::item::as<flat::Figure>(scene.named("Figure"));
        root = v3d::editor::scene::item::as<flat::Joint>(scene.named("root"));
        arm = boost::make_shared<flat::Joint>();
        arm->name("arm");
        scene.add(arm);
        BOOST_REQUIRE(scene.parent(arm->id(), root->id()));
        done(command::addSlot(subject(), root, "back"));
        done(command::addSlot(subject(), root, "front"));
        done(command::addPoint(subject("back"), glm::vec2(1.0F, 0.0F), 0.0F, "grip"));
        done(command::addPoint(subject("back"), glm::vec2(0.0F), 0.0F, "hold"));
        done(command::showInSlot(subject("back"), "grip"));
        done(command::addSkin(subject(), "coat"));
        scene.deselect();

        canvas.resize(glm::uvec2(600, 600));
        outliner.slots(slots);
        outliner.edits(document, [this](const v3d::editor::document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); });
        outliner.clock([this]() { return now; });
        outliner.icons([](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); });
        frame({});
    }

    Change::Subject subject(const std::string& slot = {}) const {
        return { .scene = document->scene(), .figure = figure, .slot = slot };
    }

    void done(const Change::Made& made) const {
        const v3d::editor::document::Outcome outcome = document->figure(made);
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
    }

    void frame(const v3d::ui::Immediate::Input& input, bool adding = false) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        outliner.draw(&layer, document->scene().get(), 1, glm::vec4(0.0F, 0.0F, 300.0F, 500.0F), adding);
        layer.end();
    }

    /**
     * A point on the row of a label, at a distance from where its text starts.
     **/
    glm::vec2 at(const std::string& label, float along = 5.0F) const {
        const auto found = std::ranges::find(written, label, &Written::text);
        BOOST_REQUIRE_MESSAGE(found != written.end(), label);
        return found->pen + glm::vec2(along, -4.0F);
    }

    /**
     * A point on the eye at the end of a label's row.
     **/
    glm::vec2 eye(const std::string& label) {
        const glm::vec2 row = at(label);
        const glm::vec4 secondary = layer.dressing().secondaryText;
        float left = 0.0F;
        for (const auto& vertex : canvas.vertices()) {
            if (vertex.colour == secondary && std::abs(vertex.position.y - row.y) < 12.0F) {
                left = std::max(left, vertex.position.x);
            }
        }
        BOOST_REQUIRE_GT(left, 0.0F);
        return { left - 2.0F, row.y };
    }

    /**
     * Press at one point and let go at another, a frame for each step.
     **/
    void drag(const glm::vec2& from, const glm::vec2& to, bool adding = false) {
        v3d::ui::Immediate::Input input;
        input.cursor = from;
        frame(input, adding);
        input.down = true;
        input.pressed = true;
        frame(input, adding);
        input.pressed = false;
        input.cursor = to;
        frame(input, adding);
        frame(input, adding);
        input.down = false;
        input.released = true;
        frame(input, adding);
        frame({}, adding);
    }

    void click(const glm::vec2& point, bool adding = false) {
        drag(point, point, adding);
    }

    /**
     * The rows as text, two spaces a level.
     **/
    std::vector<std::string> shown(const std::string& filter = {}, const std::set<std::int64_t>& folded = {}) const {
        std::vector<std::string> made;
        for (const Outliner::Row& row : Outliner::rows(*document->scene(), filter, folded)) {
            made.push_back(std::string(static_cast<std::size_t>(row.depth) * 2, ' ') + Outliner::text(row));
        }
        return made;
    }

    const flat::Slot& slot(const std::string& name) const {
        const auto found = std::ranges::find(figure->setup().slots, name, &flat::Slot::name);
        BOOST_REQUIRE_MESSAGE(found != figure->setup().slots.end(), name);
        return *found;
    }

    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<flat::Figure> figure;
    boost::shared_ptr<flat::Joint> root;
    boost::shared_ptr<flat::Joint> arm;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots = boost::make_shared<v3d::editor::selection::ChosenSlots>();
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;  /**< what each change reported **/
    double now = 0.0;
    v3d::ui::Immediate layer;
    Outliner outliner;
};

BOOST_AUTO_TEST_SUITE(outliner_figure_test)

/**
 * A joint holds its slots, the front first, before its joints. A slot holds what it can show, and
 * the skins are last. The filter keeps a record with what is above it, and each can be folded.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_holds_its_records, Bench) {
    BOOST_TEST((shown() == std::vector<std::string>{ "Figure", "  root", "    front", "    back", "      grip", "      hold", "    arm", "  Skins",
        "    default", "    coat" }), boost::test_tools::per_element());
    BOOST_TEST((shown("hol") == std::vector<std::string>{ "Figure", "  root", "    back", "      hold" }), boost::test_tools::per_element());
    BOOST_TEST((shown("", { slot("back").id, -figure->documentId() }) == std::vector<std::string>{ "Figure", "  root", "    front", "    back", "    arm",
        "  Skins" }), boost::test_tools::per_element());
}

/**
 * Each kind of item and of record has its own icon.
 **/
BOOST_FIXTURE_TEST_CASE(each_kind_has_an_icon, Bench) {
    namespace command = v3d::editor::command::figure;
    const std::vector<glm::vec2> triangle{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } };
    done(command::addBox(subject("front"), { .points = triangle }, "box"));
    done(command::addClip(subject("front"), { .points = triangle }, {}, "clip"));
    done(command::addPath(subject("front"), { .points = triangle }, {}, "path"));
    std::set<std::string> icons;
    for (const Outliner::Row& row : Outliner::rows(*document->scene(), "", {})) {
        icons.insert(Outliner::mark(row).icon);
    }
    BOOST_TEST((icons == std::set<std::string>{ "icon:figure-box", "icon:figure-clip", "icon:figure-path", "icon:figure-point", "icon:figure-skin",
        "icon:figure-slot", "icon:item-figure", "icon:item-joint-2d" }), boost::test_tools::per_element());
}

/**
 * A click on a slot, or on what it shows, chooses the slot and selects its joint. A click on an
 * item chooses no slot, and one on a skin selects the figure.
 **/
BOOST_FIXTURE_TEST_CASE(a_click_chooses_a_slot, Bench) {
    click(at("hold"));
    BOOST_CHECK(root->selected());
    BOOST_REQUIRE_EQUAL(slots->all().size(), 1U);
    BOOST_CHECK_EQUAL(slots->all()[0].slot, slot("back").id);
    BOOST_CHECK_NE(slots->all()[0].attachment, 0);
    click(at("front"), true);
    BOOST_CHECK_EQUAL(slots->all().size(), 2U);
    click(at("root"));
    BOOST_CHECK(root->selected());
    BOOST_CHECK(slots->all().empty());
    click(at("coat"));
    BOOST_CHECK(figure->selected() && !root->selected());
    BOOST_CHECK(said.empty());
}

/**
 * An eye shows an attachment in place of another, hides a slot and shows again what it showed, and
 * wears a skin and takes it off. Each is one change.
 **/
BOOST_FIXTURE_TEST_CASE(an_eye_shows_and_hides, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    click(eye("hold"));
    BOOST_CHECK_EQUAL(slot("back").shows, "hold");
    click(eye("back"));
    BOOST_CHECK_EQUAL(slot("back").shows, "");
    click(eye("back"));
    BOOST_CHECK_EQUAL(slot("back").shows, "hold");
    click(eye("hold"));
    BOOST_CHECK_EQUAL(slot("back").shows, "");
    click(eye("coat"));
    BOOST_CHECK_EQUAL(figure->setup().shown().name, "coat");
    click(eye("coat"));
    BOOST_CHECK_EQUAL(figure->setup().shown().name, "default");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 6);
    BOOST_CHECK(document->scene()->selection().empty());
}

/**
 * A slot dragged onto another joint goes to it as one change. Let go anywhere else, it stays.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_dragged_onto_a_joint, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    drag(at("back"), at("coat"));
    drag(at("back"), at("root"));
    drag(at("back"), glm::vec2(500.0F, at("arm").y));
    BOOST_CHECK_EQUAL(slot("back").joint, root->documentId());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    drag(at("back"), at("arm"));
    BOOST_CHECK_EQUAL(slot("back").joint, arm->documentId());
    BOOST_CHECK_EQUAL(slot("front").joint, root->documentId());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    document->history()->undo();
    BOOST_CHECK_EQUAL(slot("back").joint, root->documentId());
}

/**
 * Two clicks on a row, one soon after the other, open a field for its name. Two that are apart do
 * not. Every kind of row but the skins' heading can be named.
 **/
BOOST_FIXTURE_TEST_CASE(two_clicks_rename_a_row, Bench) {
    const auto rename = [this](const std::string& label, const std::string& end) {
        now += 10.0;
        click(at(label));
        now += 0.2;
        click(at(label));
        BOOST_REQUIRE_MESSAGE(layer.typing(), label);
        layer.press("end");
        BOOST_CHECK(layer.typed(end));
        layer.press("return");
        frame({});
        frame({});
        BOOST_CHECK(!layer.typing());
    };
    const std::size_t depth = document->history()->undoDepth();
    click(at("back"));
    now += 1.0;
    click(at("back"));
    BOOST_CHECK(!layer.typing());
    now += 10.0;
    click(at("Skins"));
    click(at("Skins"));
    BOOST_CHECK(!layer.typing());

    rename("back", "pack");
    BOOST_CHECK_EQUAL(figure->setup().slots[0].name, "backpack");
    rename("grip", "s");
    BOOST_CHECK_EQUAL(figure->setup().attachments[0].name, "grips");
    BOOST_CHECK_EQUAL(slot("backpack").shows, "grips");
    rename("coat", "s");
    BOOST_CHECK_EQUAL(figure->setup().skins[1].name, "coats");
    rename("arm", "let");
    BOOST_CHECK_EQUAL(arm->name(), "armlet");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
