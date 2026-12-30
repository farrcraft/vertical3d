/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/figure/order/OrderPanel.h>
#include <vertical3d/src/control/figure/order/SetupOrder.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/tests/support/Look.h>
#include <vertical3d/tests/support/Pictures.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::command::figure::Change;
using v3d::editor::control::figure::order::OrderPanel;
using v3d::editor::test::look;
namespace flat = v3d::editor::scene::item::flat;
using Names = std::vector<std::string>;
using Written = v3d::ui::typeset::Written;

/**
 * A figure whose joint holds the slots tail, body, arm and head, from the back, each with an image.
 * A draw order view of it is drawn into a region of 400 by 500, ten pixels a character. The project
 * is a directory that is removed before and after the case.
 **/
struct Bench {
    Bench() :
        project(boost::filesystem::temp_directory_path() / "v3d_order_panel"),
        layer(v3d::ui::typeset::mono(&written)) {
        boost::filesystem::remove_all(project);
        const Names images{ "tail.png", "body.png", "arm.png", "head.png" };
        for (const std::string& image : images) {
            v3d::editor::test::picture(project / image, glm::uvec2(8U));
        }
        document = boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project);
        figure = made("Figure");
        root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->selection().front());
        BOOST_REQUIRE(document->addImages(root, images).has_value());
        document->scene()->deselect();
        depth = document->history()->undoDepth();

        const auto report = [this](const v3d::editor::document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); };
        figures = boost::make_shared<v3d::editor::view::figure::Figures>([this](const std::string& path) { return project / path; },
            [](const std::string& reason) { BOOST_ERROR(reason); });
        panel = boost::make_shared<OrderPanel>(OrderPanel::Parts{ .document = document,
            .order = boost::make_shared<v3d::editor::control::figure::order::SetupOrder>(document), .slots = slots,
            .edits = boost::make_shared<v3d::editor::control::figure::Edits>(document, report), .figures = figures,
            .icons = [](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); },
            .adding = [this]() { return adding; }, .report = report });
        canvas.resize(glm::uvec2(600, 600));
        editor.id = 1;
        editor.kind = std::string(OrderPanel::KIND);
        frame({});
    }

    ~Bench() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    /**
     * A new figure, whose joint is selected.
     **/
    boost::shared_ptr<flat::Figure> made(const std::string& name) const {
        BOOST_REQUIRE(document->createFigure(name).has_value());
        return v3d::editor::scene::item::as<flat::Figure>(document->scene()->named(name));
    }

    Change::Subject subject(const std::string& slot = {}, const std::string& region = {}) const {
        return { .scene = document->scene(), .figure = figure, .slot = slot, .region = region };
    }

    void done(const Change::Made& change) const {
        const v3d::editor::document::Outcome outcome = document->figure(change);
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        panel->draw({ .ui = &layer, .layout = nullptr, .editor = &editor, .region = glm::vec4(0.0F, 0.0F, width, 500.0F) });
        layer.end();
    }

    const Written* find(const std::string& text) const {
        const auto found = std::ranges::find(written, text, &Written::text);
        return found == written.end() ? nullptr : &*found;
    }

    /**
     * A point on the row of a slot.
     **/
    glm::vec2 at(const std::string& name) const {
        const Written* const found = find(name);
        BOOST_REQUIRE_MESSAGE(found != nullptr, name);
        return found->pen + glm::vec2(5.0F, -4.0F);
    }

    /**
     * What is written on the row of a slot, from the left.
     **/
    Names row(const std::string& name) const {
        const float height = at(name).y;
        std::vector<Written> on;
        std::ranges::copy_if(written, std::back_inserter(on), [height](const Written& each) { return std::abs(each.pen.y - 4.0F - height) < 1.0F; });
        std::ranges::sort(on, {}, [](const Written& each) { return each.pen.x; });
        Names texts;
        for (const Written& each : on) {
            texts.push_back(each.text);
        }
        return texts;
    }

    /**
     * Press at one point and move to others, a frame for each, and then let go.
     **/
    void drag(const glm::vec2& from, const std::vector<glm::vec2>& through, bool release = true) {
        v3d::ui::Immediate::Input input;
        input.cursor = from;
        frame(input);
        input.down = true;
        input.pressed = true;
        frame(input);
        input.pressed = false;
        for (const glm::vec2& point : through) {
            input.cursor = point;
            frame(input);
        }
        if (release) {
            letGo(input.cursor);
        }
    }

    void letGo(const glm::vec2& at) {
        v3d::ui::Immediate::Input input;
        input.cursor = at;
        input.released = true;
        frame(input);
        frame({});
    }

    void click(const std::string& name) {
        drag(at(name), {});
    }

    /**
     * The slots in the draw order, from the back.
     **/
    Names order() const {
        Names names;
        for (const flat::Slot& slot : figure->setup().slots) {
            names.push_back(slot.name);
        }
        return names;
    }

    /**
     * The slots whose parts the views draw, from the back.
     **/
    Names drawn() const {
        Names names;
        for (const v3d::animation::rig::Part& part : figures->of(*document->scene()).front().parts) {
            if (part.kind == v3d::animation::rig::Part::Kind::Region) {
                names.push_back(figure->setup().slots[part.slot].name);
            }
        }
        return names;
    }

    Names chosen() const {
        Names names;
        for (const v3d::editor::selection::ChosenSlots::Chosen& each : slots->all()) {
            names.push_back(figure->setup().slot(each.slot)->name);
        }
        return names;
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<flat::Figure> figure;
    boost::shared_ptr<flat::Joint> root;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots = boost::make_shared<v3d::editor::selection::ChosenSlots>();
    boost::shared_ptr<v3d::editor::view::figure::Figures> figures;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;  /**< what each change reported **/
    bool adding = false;
    float width = 400.0F;
    std::size_t depth = 0;
    v3d::ui::Immediate layer;
    v3d::editor::view::AreaLayout::Editor editor;
    boost::shared_ptr<OrderPanel> panel;
};

BOOST_AUTO_TEST_SUITE(order_panel_test)

/**
 * The rows are under the figure's name, the front at the top.
 **/
BOOST_FIXTURE_TEST_CASE(the_front_is_at_the_top, Bench) {
    BOOST_CHECK(find("Figure") != nullptr);
    BOOST_CHECK_LT(at("Figure").y, at("head").y);
    BOOST_CHECK_LT(at("head").y, at("arm").y);
    BOOST_CHECK_LT(at("arm").y, at("body").y);
    BOOST_CHECK_LT(at("body").y, at("tail").y);
}

/**
 * A row has its blend mode and tells where a clip starts and ends, by the parts the engine gives.
 * The slots between are indented. A row of a slot the views do not show is dimmed. In a narrow
 * area a row keeps its name.
 **/
BOOST_FIXTURE_TEST_CASE(a_row_shows_its_slot, Bench) {
    namespace command = v3d::editor::command::figure;
    const float unclipped = at("arm").x;
    done(command::blendSlot(subject("arm"), flat::Blend::Multiply));
    done(command::showInSlot(subject("head"), ""));
    done(command::addClip(subject("tail"), { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } } }, { .slot = "arm" }, "mask"));
    done(command::showInSlot(subject("tail"), "mask"));
    frame({});
    BOOST_TEST(row("head") == (Names{ "head", "Normal" }), boost::test_tools::per_element());
    BOOST_TEST(row("arm") == (Names{ "arm", "clip ends", "Multiply" }), boost::test_tools::per_element());
    BOOST_TEST(row("body") == (Names{ "body", "Normal" }), boost::test_tools::per_element());
    BOOST_TEST(row("tail") == (Names{ "tail", "clip starts", "Normal" }), boost::test_tools::per_element());
    BOOST_CHECK_GT(at("arm").x, unclipped);
    BOOST_CHECK_EQUAL(at("arm").x, at("body").x);
    BOOST_CHECK_EQUAL(at("tail").x, unclipped);
    BOOST_CHECK_EQUAL(at("head").x, unclipped);
    BOOST_CHECK(find("head")->colour == layer.dressing().disabledText);
    BOOST_CHECK(find("arm")->colour == layer.dressing().text);

    // a clip with no end runs to the front
    done(command::endClip(subject("tail", "mask"), { .slot = "" }));
    frame({});
    BOOST_TEST(row("head") == (Names{ "head", "clip ends", "Normal" }), boost::test_tools::per_element());

    root->shown({ .views = false, .renders = true });
    width = 120.0F;
    frame({});
    BOOST_CHECK(find("arm")->colour == layer.dressing().disabledText);
    BOOST_TEST(row("arm") == Names{ "arm" }, boost::test_tools::per_element());
}

/**
 * A click chooses a slot and selects its joint, and one while adding chooses another.
 **/
BOOST_FIXTURE_TEST_CASE(a_click_chooses_a_slot, Bench) {
    click("arm");
    BOOST_TEST(chosen() == Names{ "arm" }, boost::test_tools::per_element());
    BOOST_CHECK(root->selected());
    adding = true;
    click("tail");
    BOOST_TEST(chosen() == (Names{ "arm", "tail" }), boost::test_tools::per_element());
    BOOST_CHECK(said.empty());
}

/**
 * The slot whose row is dragged goes with the cursor, and the parts the views draw follow each
 * step. The whole drag is one change, which undo takes back.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_moves_one_slot, Bench) {
    const std::string before = look(*document->scene());
    click("head");
    const glm::vec2 arm = at("arm");
    const glm::vec2 body = at("body");
    // the rows are drawn in their new places a frame after the slot moves
    drag(at("tail"), { body, arm, arm }, false);
    BOOST_TEST(order() == (Names{ "body", "arm", "tail", "head" }), boost::test_tools::per_element());
    BOOST_TEST(drawn() == order(), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(at("tail").y, arm.y);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    letGo(arm);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_TEST(said == Names{ "moved tail in the draw order of Figure" }, boost::test_tools::per_element());
    // the row let go is not clicked
    BOOST_TEST(chosen() == Names{ "head" }, boost::test_tools::per_element());
    const std::string after = look(*document->scene());
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "draw order");
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_TEST(drawn() == (Names{ "tail", "body", "arm", "head" }), boost::test_tools::per_element());
    document->history()->redo();
    BOOST_CHECK_EQUAL(look(*document->scene()), after);
}

/**
 * Every chosen slot goes along with one of them, in their order and around the row that is held.
 * A cursor past an end of the list takes them to that end.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_moves_every_chosen_slot, Bench) {
    click("head");
    adding = true;
    click("body");
    adding = false;
    const glm::vec2 tail = at("tail");
    drag(at("body"), { tail });
    BOOST_TEST(order() == (Names{ "body", "head", "tail", "arm" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_TEST(chosen() == (Names{ "head", "body" }), boost::test_tools::per_element());
    BOOST_TEST(said == Names{ "moved body, head in the draw order of Figure" }, boost::test_tools::per_element());

    drag(at("head"), { glm::vec2(at("head").x, -50.0F) });
    BOOST_TEST(order() == (Names{ "tail", "arm", "body", "head" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 2);
}

/**
 * A drag that comes back to where it began changes nothing, and neither chooses a slot. A press
 * that hardly moves is a click.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_back_changes_nothing, Bench) {
    const std::string before = look(*document->scene());
    const glm::vec2 from = at("head");
    drag(from, { at("tail"), from });
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    BOOST_CHECK(said.empty() && chosen().empty());
    drag(from, { from + glm::vec2(0.0F, 2.0F) });
    BOOST_TEST(chosen() == Names{ "head" }, boost::test_tools::per_element());
}

/**
 * A drag whose editor closes is recorded.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_ends_when_the_editor_closes, Bench) {
    drag(at("head"), { at("tail") }, false);
    panel->forget(1);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_TEST(order() == (Names{ "head", "tail", "body", "arm" }), boost::test_tools::per_element());
}

/**
 * The eye at the end of a row hides what the slot shows, and shows it again.
 **/
BOOST_FIXTURE_TEST_CASE(an_eye_hides_a_slot, Bench) {
    const auto shows = [this]() { return figure->setup().slots[2].shows; };
    // the eye takes the last line of the row
    const glm::vec2 eye(width - layer.dressing().padding - (layer.dressing().lineHeight * 0.5F), at("arm").y);
    drag(eye, {});
    BOOST_CHECK_EQUAL(shows(), "");
    BOOST_CHECK(find("arm")->colour == layer.dressing().disabledText);
    drag(eye, {});
    BOOST_CHECK_EQUAL(shows(), "arm");
    BOOST_CHECK(chosen().empty());
}

/**
 * The view lists the figure of the selection, and stays with it once nothing is selected.
 **/
BOOST_FIXTURE_TEST_CASE(it_lists_the_selected_figure, Bench) {
    const boost::shared_ptr<flat::Figure> other = made("Other");
    frame({});
    BOOST_CHECK(find("Other") != nullptr && find("Figure") == nullptr);
    BOOST_CHECK(find("The figure has no slot.") != nullptr);
    document->scene()->deselect();
    frame({});
    BOOST_CHECK(find("Other") != nullptr);
    root->selected(true);
    frame({});
    BOOST_CHECK(find("Figure") != nullptr);
    // with both selected it stays with the one it lists
    other->selected(true);
    frame({});
    BOOST_CHECK(find("Figure") != nullptr);
    BOOST_REQUIRE(document->remove({ figure, other }).has_value());
    frame({});
    BOOST_CHECK(find("The scene has no figure.") != nullptr);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
