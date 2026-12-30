/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/view/bone/Figure.h>
#include <vertical3d/src/view/bone/Figures.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::view::bone::Figure;
using v3d::editor::view::bone::Figures;
using v3d::render::realtime::canvas::Line;

glm::mat4 at(const glm::vec3& place) {
    return glm::translate(glm::mat4(1.0F), place);
}

/**
 * How far the farthest point of a figure is from its joint.
 **/
float reach(const Figure& figure) {
    Line canvas;
    v3d::editor::view::bone::draw(figure, glm::vec4(1.0F), &canvas);
    float farthest = 0.0F;
    for (const Line::Vertex& vertex : canvas.vertices()) {
        farthest = std::max(farthest, glm::distance(vertex.position, glm::vec3(figure.world[3])));
    }
    return farthest;
}

BOOST_AUTO_TEST_SUITE(bones_test)

/**
 * A joint's bones run to the joints beneath it, past an item of another kind, and not to those
 * beneath them. A joint with none beneath it has a bone to its own tip, which its scale moves.
 **/
BOOST_AUTO_TEST_CASE(a_bone_runs_to_each_joint_beneath) {
    constexpr unsigned int HIP = 1;
    constexpr unsigned int KNEE = 2;
    constexpr unsigned int FOOT = 3;
    constexpr unsigned int GROUP = 4;
    constexpr unsigned int TAIL = 5;
    const glm::vec3 tip(1.0F, 0.0F, 0.0F);
    Figures figures;
    figures.enter(HIP, at({ 0.0F, 4.0F, 0.0F }), tip);
    figures.enter(KNEE, at({ 0.0F, 2.0F, 0.0F }), tip);
    figures.enter(FOOT, glm::scale(at(glm::vec3(0.0F)), glm::vec3(3.0F)), tip);
    const std::optional<Figure> foot = figures.leave(FOOT);
    const std::optional<Figure> knee = figures.leave(KNEE);
    // the walk passes a group and a joint beneath it
    figures.enter(TAIL, at({ 0.0F, 5.0F, 0.0F }), tip);
    const std::optional<Figure> tail = figures.leave(TAIL);
    BOOST_CHECK(!figures.leave(GROUP).has_value());
    const std::optional<Figure> hip = figures.leave(HIP);

    // a figure that was not made has no ends
    const auto ends = [](const std::optional<Figure>& figure) { return figure.value_or(Figure()).ends; };
    BOOST_CHECK((ends(foot) == std::vector<glm::vec3>{ { 3.0F, 0.0F, 0.0F } }));
    BOOST_CHECK((ends(knee) == std::vector<glm::vec3>{ glm::vec3(0.0F) }));
    BOOST_CHECK((ends(tail) == std::vector<glm::vec3>{ { 1.0F, 5.0F, 0.0F } }));
    BOOST_CHECK((ends(hip) == std::vector<glm::vec3>{ { 0.0F, 2.0F, 0.0F }, { 0.0F, 5.0F, 0.0F } }));
    BOOST_CHECK(!figures.leave(HIP).has_value());
}

/**
 * A figure's sizes follow its longest bone. A joint whose bones have no length is a ball alone, and
 * one scaled to nothing is still drawn.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_sized_by_its_bones) {
    const glm::vec3 joint(1.0F, 2.0F, 3.0F);
    BOOST_CHECK_CLOSE(reach({ .world = at(joint), .ends = { joint + glm::vec3(0.0F, 20.0F, 0.0F) } }), 20.0F, 0.01F);
    BOOST_CHECK_CLOSE(reach({ .world = at(joint), .ends = { joint } }), Figure::BALL, 0.01F);

    const glm::vec3 end = joint + glm::vec3(1.0F, 1.0F, 1.0F);
    BOOST_CHECK_CLOSE(reach({ .world = glm::scale(at(joint), glm::vec3(0.0F)), .ends = { end } }), std::sqrt(3.0F), 0.01F);

    // each bone is as thick as its own length asks: the widest point off the line is a waist's
    Line canvas;
    v3d::editor::view::bone::draw({ .world = glm::mat4(1.0F), .ends = { { 0.0F, 0.0F, 10.0F } } }, glm::vec4(1.0F), &canvas);
    float widest = 0.0F;
    for (const Line::Vertex& vertex : canvas.vertices()) {
        widest = std::max(widest, glm::length(glm::vec3(vertex.position.x, vertex.position.y, 0.0F)));
    }
    BOOST_CHECK_CLOSE(widest, 10.0F * Figure::WAIST, 0.01F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
