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
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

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

using v3d::editor::control::Outliner;
using v3d::editor::scene::item::Mesh;
using Written = v3d::ui::typeset::Written;

/**
 * A cube that holds a plane and bends by a deformer of each kind the editor ships and by one it
 * does not. An outliner of it is drawn into a region of 300 by 500, ten pixels a character.
 **/
struct Bench {
    Bench() :
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_deformer_outliner")),
        layer(v3d::ui::typeset::mono(&written)) {
        using Primitive = v3d::editor::document::Document::Primitive;
        v3d::editor::test::deformable(document->scene().get());
        BOOST_REQUIRE(document->createPrimitive(Primitive::Cube).has_value());
        BOOST_REQUIRE(document->createPrimitive(Primitive::Plane).has_value());
        cube = v3d::editor::scene::item::as<Mesh>(document->scene()->named("Cube"));
        BOOST_REQUIRE(document->scene()->parent(document->scene()->named("Plane")->id(), cube->id()));
        for (const char* const kind : { "blendshape", "lattice", "skin", "wrap", "turn" }) {
            BOOST_REQUIRE(document->deform(v3d::editor::command::Deform::add(document->scene(), cube, kind, "")).has_value());
        }
        document->scene()->deselect();
        canvas.resize(glm::uvec2(600, 600));
        outliner.edits(document, [this](const v3d::editor::document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); });
        outliner.clock([this]() { return now; });
        outliner.icons([](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); });
        frame({});
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        outliner.draw(&layer, document->scene().get(), 1, glm::vec4(0.0F, 0.0F, 300.0F, 500.0F), false);
        layer.end();
    }

    glm::vec2 at(const std::string& label) const {
        const auto found = std::ranges::find(written, label, &Written::text);
        BOOST_REQUIRE_MESSAGE(found != written.end(), label);
        return found->pen + glm::vec2(5.0F, -4.0F);
    }

    /**
     * A point on the eye at the end of a label's row.
     **/
    glm::vec2 eye(const std::string& label) {
        const glm::vec2 row = at(label);
        float right = 0.0F;
        for (const auto& vertex : canvas.vertices()) {
            if (vertex.colour == layer.dressing().secondaryText && std::abs(vertex.position.y - row.y) < 12.0F) {
                right = std::max(right, vertex.position.x);
            }
        }
        BOOST_REQUIRE_GT(right, 0.0F);
        return { right - 2.0F, row.y };
    }

    void click(const glm::vec2& point) {
        v3d::ui::Immediate::Input input;
        input.cursor = point;
        frame(input);
        input.down = true;
        input.pressed = true;
        frame(input);
        input.down = false;
        input.pressed = false;
        input.released = true;
        frame(input);
        frame({});
    }

    /**
     * The rows as text, two spaces a level, with a minus before a dimmed one.
     **/
    std::vector<std::string> shown(const std::string& filter = {}, const std::set<std::int64_t>& folded = {}) const {
        std::vector<std::string> made;
        for (const Outliner::Row& row : Outliner::rows(*document->scene(), filter, folded)) {
            made.push_back(std::string(static_cast<std::size_t>(row.depth) * 2, ' ') + (row.hidden ? "-" : "") + Outliner::text(row));
        }
        return made;
    }

    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<Mesh> cube;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;  /**< what each change reported **/
    double now = 0.0;
    v3d::ui::Immediate layer;
    Outliner outliner;
};

using Names = std::vector<std::string>;

BOOST_AUTO_TEST_SUITE(outliner_deformer_test)

/**
 * A mesh holds its deformers in the order they run, before the items beneath it. They are filtered
 * and folded with it.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_holds_its_deformers, Bench) {
    BOOST_TEST((shown() == Names{ "Cube", "  Blendshape", "  Lattice", "  Skin", "  Wrap", "  Turn", "  Plane" }), boost::test_tools::per_element());
    BOOST_TEST((shown("wra") == Names{ "Cube", "  Wrap" }), boost::test_tools::per_element());
    BOOST_TEST((shown("", { cube->documentId() }) == Names{ "Cube" }), boost::test_tools::per_element());
}

/**
 * Each kind of deformer has its own icon, and a kind the editor does not ship has one too.
 **/
BOOST_FIXTURE_TEST_CASE(each_kind_has_an_icon, Bench) {
    std::set<std::string> icons;
    for (const Outliner::Row& row : Outliner::rows(*document->scene(), "", {})) {
        icons.insert(Outliner::mark(row).icon);
    }
    BOOST_TEST((icons == std::set<std::string>{ "icon:deformer", "icon:deformer-blend-shape", "icon:deformer-lattice", "icon:deformer-skin",
        "icon:deformer-wrap", "icon:item-mesh" }), boost::test_tools::per_element());
}

/**
 * A click on a deformer's eye switches it as one change, and selects nothing. One that is off is
 * dimmed. A click on its row selects the mesh.
 **/
BOOST_FIXTURE_TEST_CASE(a_deformer_is_switched, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    click(eye("Skin"));
    BOOST_CHECK(!cube->deformers().named("Skin")->on);
    BOOST_CHECK(document->scene()->selection().empty());
    BOOST_CHECK_EQUAL(shown()[3], "  -Skin");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    click(eye("Skin"));
    BOOST_CHECK(cube->deformers().named("Skin")->on);
    BOOST_CHECK_EQUAL(said.size(), 2U);
    BOOST_CHECK(cube->shown().views);
    click(at("Skin"));
    BOOST_CHECK(cube->selected());
}

/**
 * Two clicks on a deformer's row open a field for its name, which is given as one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_deformer_is_renamed, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    click(at("Wrap"));
    now += 0.2;
    click(at("Wrap"));
    BOOST_REQUIRE(layer.typing());
    layer.press("end");
    BOOST_CHECK(layer.typed("s"));
    layer.press("return");
    frame({});
    frame({});
    BOOST_CHECK(cube->deformers().named("Wraps") != nullptr);
    BOOST_CHECK_EQUAL(cube->name(), "Cube");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
