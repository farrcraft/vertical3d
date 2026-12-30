/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Groups.h>
#include <api/interchange/tests/Recorded.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace weight = v3d::editor::command::weight;
using v3d::editor::document::Outcome;
using Points = std::vector<glm::vec3>;

/** The frames Blender's points are recorded at. The clip has a key on each. **/
constexpr std::array FRAMES{ 0, 18, 24 };

/** How many points the character has. **/
constexpr std::size_t POINTS = 728;

/**
 * A document that holds a file's character, in a project directory of its own.
 **/
struct Character {
    Character(const std::string& project, const boost::filesystem::path& file) :
        scratch(project),
        document(boost::make_shared<v3d::log::Logger>(), scratch.project()) {
        checkWhole(document.importScene(file));
        // a stage holds the keys on the timeline's frames alone
        BOOST_REQUIRE(document.timing(24.0F, FRAMES[0], FRAMES[2]).has_value());
        body = v3d::editor::headless::onlyMesh(*document.scene(), "Body");
    }

    /** Check that an import or an export did all it was asked, and left nothing out. **/
    static void checkWhole(const Outcome& outcome) {
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
        BOOST_CHECK_MESSAGE(!outcome->message.contains("which the log lists"), outcome->message);
    }

    /** Where each point of the body is in the scene on a frame. **/
    Points shown(int frame) const {
        const v3d::editor::scene::evaluation::Evaluation evaluation = document.scene()->evaluate(static_cast<float>(frame));
        const boost::shared_ptr<const v3d::brep::BRep> shape = evaluation.shape(*body).geometry;
        const glm::mat4 world = evaluation.placed(body->id()).world;
        Points points;
        points.reserve(shape->vertexCount());
        for (v3d::brep::Index point = 0; point < shape->vertexCount(); point++) {
            points.emplace_back(world * glm::vec4(shape->vertex(point)->point(), 1.0F));
        }
        return points;
    }

    std::vector<Points> played() const {
        std::vector<Points> frames;
        frames.reserve(FRAMES.size());
        for (const int frame : FRAMES) {
            frames.push_back(shown(frame));
        }
        return frames;
    }

    /**
     * Paint the front of the left hip into the group of the thigh, as the leg stands lifted. The
     * hip then goes up with the leg.
     **/
    Outcome paint() {
        document.goTo(FRAMES[1]);
        const Points rest = shown(FRAMES[0]);
        const auto hip = std::ranges::min_element(rest, {}, [](const glm::vec3& point) { return glm::distance(point, glm::vec3(0.08F, 1.0F, 0.12F)); });
        const glm::vec3 at = shown(FRAMES[1])[static_cast<std::size_t>(std::distance(rest.begin(), hip))];
        const weight::Change::Subject subject{ .scene = document.scene(), .mesh = body };
        const v3d::brep::weight::brush::Brush brush{ .radius = 0.12F, .strength = 0.8F };
        const auto shares = weight::stroked(subject, brush, { at }, std::nullopt);
        BOOST_REQUIRE_MESSAGE(shares.has_value(), (shares ? std::string() : shares.error().reason));
        // Blender's USD exporter writes a dot in a name as an underscore
        const bool dotted = v3d::brep::weight::groupNamed(*body->geometry(), "Thigh.L").has_value();
        return document.weigh(weight::paint(subject, { .group = dotted ? "Thigh.L" : "Thigh_L", .brush = brush, .limit = 4 }, *shares));
    }

    v3d::editor::headless::Scratch scratch;
    v3d::editor::document::Document document;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> body;
};

/** What a record of Blender's holds. **/
boost::json::object recorded(const std::string& name) {
    std::ifstream stream("fixtures/" + name);
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    return boost::json::parse(text).as_object();
}

/** The furthest any point of either list is from the nearest of the other. **/
float apart(const Points& one, const Points& other) {
    float most = 0.0F;
    for (const auto& [from, to] : { std::pair(&one, &other), std::pair(&other, &one) }) {
        for (const glm::vec3& point : *from) {
            float least = std::numeric_limits<float>::max();
            for (const glm::vec3& place : *to) {
                least = std::min(least, glm::distance(point, place));
            }
            most = std::max(most, least);
        }
    }
    return most;
}

BOOST_AUTO_TEST_SUITE(character_files_test)

/**
 * A character modelled, rigged and keyed in Blender comes into the editor from either format as
 * Blender shows it. A stroke of the weight brush changes how it bends, and undo takes that back.
 * The painted character goes out in the format it came in. The editor and Blender each read back
 * what was painted.
 *
 * make_blender_character.py makes the character and blender_character.json. blender_painted.json
 * is what read_exports.py records of written/blender_painted.glb and .usda, from a directory that
 * holds them as blender_shapes.glb and .usda. A copy of the script writes the record beside
 * itself, as blender_shapes.json.
 *
 * Covers the base: 64daefada added the export of a skin, and the import and the brush came before.
 * Checked by having Evaluator::updateMesh() pass over a geometry that has counted a change. The
 * stroke then moves nothing, which fails this case.
 **/
BOOST_AUTO_TEST_CASE(a_character_of_blender_is_painted_and_goes_back) {
    const boost::json::object came = recorded("blender_character.json");
    const boost::json::object back = recorded("blender_painted.json");
    for (const std::string& format : std::vector<std::string>{ "glb", "usda" }) {
        BOOST_TEST_CONTEXT(format) {
            Character character("character_" + format, "fixtures/blender_character." + format);
            BOOST_CHECK_EQUAL(character.body->geometry()->vertexCount(), POINTS);
            const std::vector<Points> before = character.played();
            for (std::size_t each = 0; each < before.size(); each++) {
                BOOST_TEST_CONTEXT("frame " << FRAMES[each]) {
                    v3d::interchange::test::checkRecorded(came.at(std::to_string(FRAMES[each])).as_array(), before[each]);
                }
            }

            const Outcome painted = character.paint();
            BOOST_REQUIRE_MESSAGE(painted.has_value(), (painted ? std::string() : painted.error().reason));
            const std::vector<Points> after = character.played();
            BOOST_CHECK_SMALL(apart(after[0], before[0]), 1e-5F);
            BOOST_CHECK_GT(apart(after[1], before[1]), 0.02F);
            BOOST_REQUIRE(character.document.undo().has_value());
            BOOST_CHECK(character.played() == before);
            BOOST_REQUIRE(character.document.redo().has_value());
            BOOST_CHECK(character.played() == after);

            const boost::filesystem::path file = boost::filesystem::path("written") / ("blender_painted." + format);
            Character::checkWhole(character.document.exportScene(file));
            const Character again("character_again_" + format, file);
            const boost::json::object& read = back.at("blender_shapes." + format).as_object();
            BOOST_REQUIRE_EQUAL(read.size(), 1U);
            const boost::json::object& points = read.begin()->value().as_object().at("points").as_object();
            for (std::size_t each = 0; each < after.size(); each++) {
                BOOST_TEST_CONTEXT("painted, frame " << FRAMES[each]) {
                    BOOST_CHECK_SMALL(apart(again.shown(FRAMES[each]), after[each]), 1e-4F);
                    v3d::interchange::test::checkRecorded(points.at(std::to_string(FRAMES[each])).as_array(), after[each]);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
