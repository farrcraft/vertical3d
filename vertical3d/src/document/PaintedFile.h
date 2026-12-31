/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::document {

/**
 * The layers of a PSD or a PSB as figures show them.
 **/
struct PaintedFile final {
    glm::uvec2 size{ 1U };                                      /**< of the canvas, in pixels **/
    std::vector<scene::exchange::painted::Layer> layers{};      /**< from the back to the front **/
    std::vector<std::string> notes{};                           /**< what the layers do not show as they were painted, one line each **/

    /**
     * @return the file's layers, or why it has none a figure can show
     **/
    [[nodiscard]] static std::expected<PaintedFile, v3d::type::Failure> read(const boost::filesystem::path& file);
};

};  // namespace v3d::editor::document
