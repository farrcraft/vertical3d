/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Readout.h"

#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/paint/Painter.h>
#include <api/ui/paint/Type.h>
#include <vertical3d/src/scene/game/Difference.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::game {

namespace {

/**
 * How tall a row is, and how far down it the text's baseline is, as parts of the text's size.
 **/
constexpr float ROW = 1.4F;
constexpr float BASELINE = 1.05F;

};  // namespace

/**
 **/
std::vector<std::string> lines(const scene::game::Difference& difference, scene::Length unit) {
    if (difference.skins == 0) {
        return { "Game skins: no mesh shown has one" };
    }
    std::vector<std::string> made;
    if (difference.furthest > 0.0F) {
        made.push_back(std::format("Game skins: {} is up to {:.3g} {} off", difference.mesh, difference.furthest, scene::symbol(unit)));
    } else {
        made.emplace_back("Game skins: the same as the editor's");
    }
    if (difference.apart > 0) {
        made.push_back(std::format("{} bound apart from a mesh with the same joints, and a game's joint has one bind",
            difference.apart == 1 ? "1 mesh is" : std::to_string(difference.apart) + " meshes are"));
    }
    return made;
}

/**
 **/
void draw(v3d::render::realtime::canvas::Canvas* canvas, const ViewPort& view, const std::vector<std::string>& lines, const Look& look,
    const v3d::ui::paint::Type& type) {
    const glm::vec4& region = view.region();
    const float room = region.z - look.right - (look.padding * 4.0F);
    if (!view.visible().gameSkins || !type.set() || room <= 0.0F || region.w <= 0.0F) {
        return;
    }
    std::vector<std::string> rows;
    float wide = 0.0F;
    for (const std::string& line : lines) {
        for (const std::string& row : type.rows(line, room)) {
            rows.push_back(row);
            wide = std::max(wide, type.width(row));
        }
    }
    const float tall = type.size() * ROW;
    const glm::vec2 min = glm::vec2(region.x, region.y + look.top) + look.padding;
    const glm::vec2 inner = min + look.padding;
    v3d::ui::paint::fillBox(canvas, min, inner + glm::vec2(wide, tall * static_cast<float>(rows.size())) + look.padding, look.radius, look.plate);
    for (std::size_t row = 0; row < rows.size(); row++) {
        type.draw(canvas, rows[row], inner + glm::vec2(0.0F, (tall * static_cast<float>(row)) + (type.size() * BASELINE)), look.text);
    }
}

};  // namespace v3d::editor::view::game
