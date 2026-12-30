/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * A properties editor over a new document, drawn into a region of 400 by 1500, ten pixels a
 * character. A suite adds what it shows, and gives it the words that a change is seen by.
 **/
struct Pane {
    using Written = v3d::ui::typeset::Written;

    /**
     * @param place a name for the project's directory that no other suite uses
     **/
    explicit Pane(const std::string& place) :
        document(boost::make_shared<document::Document>(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / place)),
        layer(v3d::ui::typeset::mono(&written)),
        editor(document, [this](const document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); }) {
        canvas.resize(glm::uvec2(800, 1600));
        editor.icons([](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); });
    }

    void select(const std::string& name) {
        document->scene()->deselect();
        document->scene()->named(name)->selected(true);
        frame({});
        frame({});
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        editor.draw(&layer, 1, glm::vec4(0.0F, 0.0F, 400.0F, 1500.0F));
        layer.end();
    }

    /** Whether a text that starts so was drawn. **/
    bool wrote(const std::string& text) const {
        return std::ranges::any_of(written, [&text](const Written& each) { return each.text.starts_with(text); });
    }

    /**
     * A point in the widget whose label starts with a text, the first after another was drawn.
     **/
    glm::vec2 at(const std::string& label, const std::string& after) const {
        const auto starts = [](const std::string& text) { return [&text](const Written& each) { return each.text.starts_with(text); }; };
        const auto from = std::find_if(written.begin(), written.end(), starts(after));
        BOOST_REQUIRE_MESSAGE(from != written.end(), after);
        const auto found = std::find_if(from, written.end(), starts(label));
        BOOST_REQUIRE_MESSAGE(found != written.end(), label);
        return found->pen + glm::vec2(5.0F, -4.0F);
    }

    /**
     * A point on the icon at the end of a row.
     **/
    glm::vec2 end(const std::string& label, const std::string& after) {
        const glm::vec2 row = at(label, after);
        float right = 0.0F;
        for (const auto& vertex : canvas.vertices()) {
            if (vertex.colour == layer.dressing().secondaryText && std::abs(vertex.position.y - row.y) < 12.0F) {
                right = std::max(right, vertex.position.x);
            }
        }
        BOOST_REQUIRE_GT(right, 0.0F);
        return { right - 2.0F, row.y };
    }

    /**
     * Press at a point, move in steps, and let go, a frame for each.
     **/
    void drag(const glm::vec2& from, const std::vector<float>& steps) {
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
        input.down = false;
        input.released = true;
        frame(input);
        frame({});
    }

    void click(const glm::vec2& point) {
        drag(point, {});
    }

    /**
     * Choose a name of a list, which is drawn over everything else.
     **/
    void pick(const glm::vec2& list, const std::string& name) {
        click(list);
        const auto found = std::find_if(written.rbegin(), written.rend(), [&name](const Written& each) { return each.text == name; });
        BOOST_REQUIRE_MESSAGE(found != written.rend(), name);
        click(found->pen + glm::vec2(5.0F, -4.0F));
        frame({});
    }

    /**
     * Do something to the editor, and check that it is one change of a name that undo takes back.
     **/
    void one(const std::string& name, const std::function<void()>& act) {
        BOOST_TEST_CONTEXT(name) {
            const std::size_t depth = document->history()->undoDepth();
            const std::string before = look();
            act();
            const std::string after = look();
            BOOST_CHECK_NE(after, before);
            BOOST_REQUIRE_EQUAL(document->history()->undoDepth(), depth + 1);
            BOOST_CHECK_EQUAL(document->history()->undo()->name(), name);
            BOOST_CHECK_EQUAL(look(), before);
            document->history()->redo();
            BOOST_CHECK_EQUAL(look(), after);
            frame({});
        }
    }

    boost::shared_ptr<document::Document> document;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;          /**< what each change reported **/
    std::function<std::string()> look;      /**< writes what the suite's changes are to **/
    v3d::ui::Immediate layer;
    control::PropertiesEditor editor;
};

};  // namespace v3d::editor::test
