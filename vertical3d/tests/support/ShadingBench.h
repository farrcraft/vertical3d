/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Primitives.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * A document of one cube, and a layer that draws a shading panel over it into a 400 by 900 region.
 * The layer measures ten pixels a character and records what it writes. What each operation the
 * panel asks for did is kept.
 **/
class ShadingBench {
 public:
    ShadingBench() :
        document(boost::make_shared<document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_shading_panels")),
        cube(boost::make_shared<scene::item::Mesh>(v3d::brep::cube())),
        chosen(boost::make_shared<selection::ChosenMaterial>()),
        layer(v3d::ui::typeset::mono(&written)) {
        cube->name("Cube");
        document->scene()->add(cube);
        canvas.resize(glm::uvec2(500, 1000));
    }

    /**
     * Where a panel is drawn.
     **/
    static glm::vec4 region() {
        return glm::vec4(0.0F, 0.0F, 400.0F, 900.0F);
    }

    /**
     * Draw one frame under some input.
     **/
    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        layer.begin(&canvas, input);
        panel();
        layer.end();
    }

    /**
     * Move to a point, press on it and let go, with a frame drawn after.
     **/
    void click(const glm::vec2& at) {
        drag(at, at);
        frame(input(at, false, false, false));
    }

    /**
     * Press on one point and let go on another, by way of a frame that holds the press there.
     **/
    void drag(const glm::vec2& from, const glm::vec2& to) {
        frame(input(from, false, false, false));
        frame(input(from, true, true, false));
        frame(input(to, true, false, false));
        frame(input(to, false, false, true));
    }

    /**
     * Click a widget whose text was written, or one a number of pixels to its right.
     * @return whether the text was there
     **/
    bool click(const std::string& text, float right = 0.0F) {
        const std::optional<glm::vec2> found = at(text);
        if (found) {
            click(*found + glm::vec2(right, 0.0F));
        }
        return found.has_value();
    }

    /**
     * Type over what the field that holds the keyboard has, and end it with a return.
     **/
    void type(const std::string& text) {
        v3d::ui::Immediate::Input typed;
        typed.cursor = glm::vec2(-1.0F);
        frame(typed);
        layer.press("end");
        for (int count = 0; count < 40; count++) {
            layer.press("backspace");
        }
        layer.typed(text);
        frame(typed);
        layer.press("return");
        frame(typed);
        frame(typed);
    }

    /**
     * @return a point inside the widget whose text was written, the first of that text, or
     *         else the first line that starts with it
     **/
    std::optional<glm::vec2> at(const std::string& text) const {
        for (const v3d::ui::typeset::Written& each : written) {
            if (each.text == text) {
                return each.pen + glm::vec2(2.0F, -4.0F);
            }
        }
        // a slider writes its label and its value as one line
        for (const v3d::ui::typeset::Written& each : written) {
            if (each.text.starts_with(text + " ")) {
                return each.pen + glm::vec2(2.0F, -4.0F);
            }
        }
        return std::nullopt;
    }

    static v3d::ui::Immediate::Input input(const glm::vec2& cursor, bool down, bool pressed, bool released) {
        v3d::ui::Immediate::Input made;
        made.cursor = cursor;
        made.down = down;
        made.pressed = pressed;
        made.released = released;
        return made;
    }

    boost::shared_ptr<document::Document> document;
    boost::shared_ptr<scene::item::Mesh> cube;
    boost::shared_ptr<selection::ChosenMaterial> chosen;
    std::vector<document::Outcome> reported;
    std::function<void()> panel;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<v3d::ui::typeset::Written> written;
    v3d::ui::Immediate layer;
};

};  // namespace v3d::editor::test
