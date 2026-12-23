/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <api/ui/Image.h>
#include <vertical3d/src/control/shading/InputEdit.h>
#include <vertical3d/src/control/shading/InputRows.h>
#include <vertical3d/src/control/shading/MaterialEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/render/DisplayColours.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>
#include <vertical3d/tests/support/ShadingBench.h>

#include <cstddef>
#include <functional>
#include <string>
#include <variant>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::control::shading::InputRows;
using v3d::editor::control::shading::MaterialEditor;

/**
 * A material editor on a bench, over a scene of one material, Paint. What it asks a file for is
 * kept, and a case answers it.
 **/
struct Editor : v3d::editor::test::ShadingBench {
    Editor() :
        paint(v3d::material::Material::make("Paint")),
        editor(InputRows::Parts{ .document = document, .colours = boost::make_shared<v3d::editor::render::DisplayColours>(),
            .report = [this](const v3d::editor::document::Outcome& outcome) { reported.push_back(outcome); },
            .browse = [this](const boost::filesystem::path& current, const std::function<void(const boost::filesystem::path&)>& answered) {
                asked = current;
                answer = answered;
            },
            .icons = [](const std::string&) { return v3d::ui::Image(); } }, chosen) {
        document->scene()->add(paint);
        panel = [this]() { editor.draw(&layer, 1, region()); };
        frame({});
    }

    /**
     * @return what feeds an input of Paint, or null when it is not set
     **/
    const v3d::material::Input* input(const std::string& name) const {
        const boost::shared_ptr<const v3d::material::Material> held = document->scene()->material(paint.id);
        const auto& inputs = v3d::material::test::required(held->surface).inputs;
        const auto found = inputs.find(name);
        return found == inputs.end() ? nullptr : &found->second;
    }

    /**
     * Click a button at the right end of the row a label is in, counted from the last.
     **/
    void button(const std::string& label, int fromLast) {
        const float side = layer.dressing().barHeight;
        const glm::vec2 row = v3d::material::test::required(at(label));
        click(glm::vec2(region().z - layer.dressing().padding - (side * 0.5F) - (static_cast<float>(fromLast) * (side + layer.dressing().spacing)), row.y));
    }

    v3d::material::Material paint;
    MaterialEditor editor;
    boost::filesystem::path asked;
    std::function<void(const boost::filesystem::path&)> answer;
};

BOOST_AUTO_TEST_SUITE(material_editor_test)

/**
 * Selecting an item shows its slots, and the inputs of the material its first slot wears. With no
 * material chosen the editor says so. The base and specular inputs are shown, and a click on
 * another lobe's heading shows its own.
 **/
BOOST_FIXTURE_TEST_CASE(it_shows_what_the_selected_item_wears, Editor) {
    BOOST_CHECK(at("No material is chosen"));
    BOOST_REQUIRE(document->assignMaterial({ cube }, paint.id).has_value());
    cube->selected(true);
    frame({});
    BOOST_CHECK(chosen->id() == paint.id);
    BOOST_CHECK(at("Cube"));
    BOOST_CHECK(at(cube->geometry()->slots().front() + " - Paint"));
    BOOST_CHECK(at("Base"));
    BOOST_CHECK(at("Thin Film"));
    const auto shown = written.size();
    BOOST_REQUIRE(click("Emission"));
    BOOST_CHECK_GT(written.size(), shown);
}

/**
 * A slot is renamed as its field's typing ends.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_renamed, Editor) {
    BOOST_REQUIRE(document->assignMaterial({ cube }, paint.id).has_value());
    cube->selected(true);
    frame({});
    BOOST_REQUIRE(click(cube->geometry()->slots().front() + " - Paint"));
    BOOST_REQUIRE(click("Slot", 60.0F));
    BOOST_REQUIRE(layer.typing());
    type("Body");
    BOOST_CHECK_EQUAL(cube->geometry()->slots().front(), "Body");
    BOOST_CHECK(cube->material("Body") == paint.id);
    BOOST_CHECK(at("Body - Paint"));
}

/**
 * A drag of a slider changes the material as it moves, and is one change in the history when it is
 * let go. Undo puts back an input that was not set.
 **/
BOOST_FIXTURE_TEST_CASE(a_drag_of_a_slider_is_one_change, Editor) {
    chosen->choose(paint.id);
    frame({});
    const glm::vec2 from = v3d::material::test::required(at("Roughness"));
    const std::size_t depth = document->history()->undoDepth();
    frame(ShadingBench::input(from, false, false, false));
    frame(ShadingBench::input(from, true, true, false));
    frame(ShadingBench::input(from + glm::vec2(40.0F, 0.0F), true, false, false));
    const v3d::material::Input* const held = input("specular_roughness");
    BOOST_REQUIRE(held != nullptr);
    const float during = std::get<float>(std::get<v3d::material::Constant>(*held).value);
    BOOST_CHECK_GT(during, 0.0F);
    BOOST_CHECK_LT(during, 1.0F);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    frame(ShadingBench::input(from + glm::vec2(80.0F, 0.0F), true, false, false));
    frame(ShadingBench::input(from + glm::vec2(80.0F, 0.0F), false, false, true));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    document->history()->undo();
    BOOST_CHECK(v3d::material::test::required(document->scene()->material(paint.id)->surface).inputs.empty());
}

/**
 * The picture button asks for an image, and the one chosen feeds the input as one change. A list
 * under the row says which channel a number reads, and the clear button puts the default back.
 **/
BOOST_FIXTURE_TEST_CASE(a_texture_is_chosen_and_cleared, Editor) {
    chosen->choose(paint.id);
    frame({});
    button("Metalness", 1);
    BOOST_REQUIRE(answer);
    BOOST_CHECK(asked.empty());
    BOOST_CHECK(input("base_metalness") == nullptr);
    answer("C:/textures/robot_metallic.png");
    frame({});
    const v3d::material::Input* held = input("base_metalness");
    BOOST_REQUIRE(held != nullptr);
    BOOST_CHECK_EQUAL(std::get<v3d::material::Texture>(*held).file, "C:/textures/robot_metallic.png");
    BOOST_CHECK(at("robot_metallic.png"));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);

    // the list opens under its row, and its third choice is the green channel
    BOOST_REQUIRE(click("First"));
    BOOST_REQUIRE(click("Green"));
    held = input("base_metalness");
    BOOST_REQUIRE(held != nullptr);
    BOOST_CHECK(std::get<v3d::material::Texture>(*held).channel == v3d::material::Texture::Channel::Green);

    // another image keeps the channel, and the dialog starts beside the last
    button("Metalness", 1);
    BOOST_CHECK(asked == boost::filesystem::path("C:/textures/robot_metallic.png"));
    answer("C:/textures/robot_orm.png");
    held = input("base_metalness");
    BOOST_REQUIRE(held != nullptr);
    BOOST_CHECK(std::get<v3d::material::Texture>(*held).channel == v3d::material::Texture::Channel::Green);

    frame({});
    button("Metalness", 0);
    BOOST_CHECK(input("base_metalness") == nullptr);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 4U);
    for (const v3d::editor::document::Outcome& outcome : reported) {
        BOOST_CHECK(outcome.has_value());
    }
}

/**
 * An edit is recorded when another material is shown before its drag ends, and dropped when the
 * history is cleared under it.
 **/
BOOST_FIXTURE_TEST_CASE(an_edit_left_behind_is_recorded_or_dropped, Editor) {
    v3d::editor::control::shading::InputEdit edit(document);
    const auto half = [](float value) { return v3d::material::Constant{ .type = v3d::material::Type::Float, .value = value }; };
    edit.write(paint.id, { .input = "base_metalness" }, half(0.25F));
    edit.write(paint.id, { .input = "base_metalness" }, half(0.5F));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
    // an edit of another input ends the first, and a value outside its range is not set
    edit.write(paint.id, { .input = "specular_roughness" }, half(0.75F));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
    edit.write(paint.id, { .input = "specular_roughness" }, half(7.0F));
    BOOST_CHECK_EQUAL(std::get<float>(std::get<v3d::material::Constant>(*input("specular_roughness")).value), 0.75F);
    document->history()->clear();
    edit.finish();
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

/**
 * The colours shown are the display's: a linear half is 0.735, the constant's own space is
 * converted, and an input nothing sets has its default.
 **/
BOOST_AUTO_TEST_CASE(a_colour_is_shown_as_the_display_encodes_it) {
    v3d::editor::render::DisplayColours colours;
    BOOST_CHECK_CLOSE(colours.shown(glm::vec3(0.5F), "lin_rec709_scene").g, 0.735F, 1.0F);
    BOOST_CHECK_CLOSE(colours.shown(glm::vec3(0.5F), "srgb_rec709_scene").g, 0.5F, 1.0F);
    // the default base colour is a linear 0.8
    BOOST_CHECK_CLOSE(colours.baseOf(v3d::material::Material::make("Plain")).g, 0.906F, 1.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
