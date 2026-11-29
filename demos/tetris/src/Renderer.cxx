/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

#include <api/asset/Manager.h>
#include <api/asset/media/kind/Image.h>
#include <api/image/Image.h>
#include <api/image/TextureAtlas.h>
#include <api/log/Logger.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/shell/Screen.h>
#include <api/window/Window.h>
#include <api/render/realtime/renderer/Quad.h>

#include "GameBoard.h"
#include "Piece.h"
#include "Tetrad.h"

#include <algorithm>
#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include <boost/lexical_cast.hpp>
#include <boost/make_shared.hpp>

/**
 **/
TetrisRenderer::TetrisRenderer(const boost::shared_ptr<v3d::log::Logger>& logger, v3d::shell::Shell* shell) :
    shell_(shell), logger_(logger), engine_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> TetrisRenderer::start(const boost::shared_ptr<v3d::window::Window>& window,
    const boost::shared_ptr<v3d::asset::Manager>& assetManager) {
    if (std::expected<void, v3d::type::Failure> initialized = engine_.initialize(window); !initialized) {
        return initialized;
    }
    engine_.clearColour(backgroundColour);

    if (std::expected<void, v3d::type::Failure> loaded = loadPieces(assetManager, logger_); !loaded) {
        return loaded;
    }

    // after the engine is initialized, because the screen's atlas is uploaded through it
    shell_->present(&engine_, v3d::shell::Shell::game());
    screen_ = shell_->screen();
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> TetrisRenderer::loadPieces(const boost::shared_ptr<v3d::asset::Manager>& assetManager, const boost::shared_ptr<v3d::log::Logger>& logger) {
    // pack the block textures into one atlas. Every block in the well then samples the same
    // texture, so the whole board is one batch and not one per colour
    v3d::image::TextureAtlas atlas(atlasSize, atlasSize, 3, logger);

    for (const char* const colour : colours) {
        const std::string name = std::string("pieces/") + colour + ".tga";
        const std::expected<boost::shared_ptr<v3d::asset::media::kind::Image>, v3d::type::Failure> asset =
            assetManager->load<v3d::asset::media::kind::Image>(name);
        if (!asset) {
            logger_->get()->error("unable to load the piece texture {}: {}", name, asset.error().reason);
            continue;
        }
        const boost::shared_ptr<v3d::image::Image> image = (*asset)->image();
        if (!image) {
            logger_->get()->error("unable to load the piece texture {}: it holds no image", name);
            continue;
        }
        if (image->format() != v3d::image::Image::Format::RGB) {
            logger_->get()->error("the piece texture {} is not 24 bit, which is what the atlas packs", name);
            continue;
        }

        const glm::ivec4 region = atlas.region(image->width(), image->height());
        if (region.x < 0) {
            logger_->get()->error("the piece atlas is too small to fit {}", name);
            continue;
        }
        atlas.region(region, image->data(), image->width() * 3);

        // half a texel in on every side, so that filtering a block down to a cell samples
        // texel centres rather than the empty gutter the atlas packs around a region
        const float size = static_cast<float>(atlasSize);
        Sprite sprite;
        sprite.uv0 = glm::vec2((static_cast<float>(region.x) + 0.5F) / size, (static_cast<float>(region.y) + 0.5F) / size);
        sprite.uv1 = glm::vec2((static_cast<float>(region.x + region.z) - 0.5F) / size, (static_cast<float>(region.y + region.w) - 0.5F) / size);
        sprites_[colour] = sprite;
    }

    std::expected<v3d::render::realtime::resource::TextureHandle, v3d::type::Failure> pieces = engine_.textures()->texture(atlas.image());
    if (!pieces) {
        return std::unexpected(std::move(pieces.error()));
    }
    pieces_ = *pieces;
    return {};
}

/**
 **/
void TetrisRenderer::scene(const boost::shared_ptr<TetrisScene>& scene) {
    scene_ = scene;
}

/**
 **/
void TetrisRenderer::shutdown() {
    engine_.shutdown();
}

/**
 **/
void TetrisRenderer::resize(int width, int height) {
    if (scene_) {
        scene_->resize(width, height);
    }
}

/**
 **/
TetrisRenderer::Layout TetrisRenderer::layout() const {
    const GameBoard* board = scene_->board();
    const float rows = static_cast<float>(board->rows());
    const float columns = static_cast<float>(board->columns());
    const float width = static_cast<float>(screen_->canvas().width());
    const float height = static_cast<float>(screen_->canvas().height());

    Layout metrics;
    // the well has to fit vertically, and the well plus its panel horizontally
    metrics.cell = std::max(1.0F, std::min((height - (2.0F * margin)) / rows, (width - (2.0F * margin)) / (columns + panelCells)));
    const float total = metrics.cell * (columns + panelCells);
    metrics.origin = glm::vec2((width - total) * 0.5F, (height - (metrics.cell * rows)) * 0.5F);
    return metrics;
}

/**
 **/
std::expected<void, v3d::type::Failure> TetrisRenderer::draw() {
    if (!scene_) {
        return {};
    }

    if (const std::expected<bool, v3d::type::Failure> begun = screen_->begin(shell_->ui().get()); !begun || !*begun) {
        return begun.transform([](bool) {});
    }
    if (screen_->resized()) {
        resize(static_cast<int>(screen_->canvas().width()), static_cast<int>(screen_->canvas().height()));
    }

    const Layout metrics = layout();
    drawWell(metrics);
    drawBlocks(metrics);
    drawFalling(metrics);
    drawPanel(metrics);

    shell_->draw();

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass =
        engine_.frame()->pass(v3d::render::realtime::WindowRenderer::colourPass);
    engine_.quads()->submit(screen_->canvas(), pass.get());

    return engine_.renderFrame();
}

/**
 **/
void TetrisRenderer::drawWell(const Layout& metrics) {
    const GameBoard* board = scene_->board();
    const glm::vec2 min = metrics.origin;
    const glm::vec2 max = min + glm::vec2(metrics.cell * static_cast<float>(board->columns()), metrics.cell * static_cast<float>(board->rows()));
    const float border = 2.0F;

    // the well's edge is the theme's, so it takes the game's colours with the panel beside it
    screen_->canvas().rect(min - glm::vec2(border, border), max + glm::vec2(border, border), screen_->components().dressing().border);
    screen_->canvas().rect(min, max, wellColour);
}

/**
 **/
void TetrisRenderer::drawBlocks(const Layout& metrics) {
    const GameBoard* board = scene_->board();
    for (unsigned int row = 0; row < board->rows(); row++) {
        for (unsigned int column = 0; column < board->columns(); column++) {
            const Piece piece = board->piece(column, row);
            if (piece.color() == Piece::COLOR_EMPTY) {
                continue;
            }
            const glm::vec2 min = metrics.origin + glm::vec2(static_cast<float>(column) * metrics.cell, static_cast<float>(row) * metrics.cell);
            drawBlock(piece.str(), min, metrics.cell);
        }
    }
}

/**
 **/
void TetrisRenderer::drawFalling(const Layout& metrics) {
    const Tetrad& tetrad = scene_->board()->currentTetrad();
    const Tetrad::PositionType position = tetrad.position();
    // a tetrad's position is the cell its 4x4 layout starts at, not the cell its first
    // filled block is in
    const glm::vec2 origin = metrics.origin + glm::vec2(static_cast<float>(position.first) * metrics.cell, static_cast<float>(position.second) * metrics.cell);
    drawTetrad(tetrad, origin, metrics.cell);
}

/**
 **/
void TetrisRenderer::drawTetrad(const Tetrad& tetrad, const glm::vec2& origin, float cell) {
    if (!tetrad.initialized()) {
        return;
    }
    const Tetrad::ShapeInfo& shape = tetrad.shape();
    // the layout's first index is the row and its second the column, the same order
    // GameBoard::fits() and GameBoard::lockTetrad() read it in
    for (unsigned int row = 0; row < 4; row++) {
        for (unsigned int column = 0; column < 4; column++) {
            if (shape.layout_[row][column] == 0) {
                continue;
            }
            drawBlock(shape.color_, origin + glm::vec2(static_cast<float>(column) * cell, static_cast<float>(row) * cell), cell);
        }
    }
}

/**
 **/
void TetrisRenderer::drawBlock(const std::string& colour, const glm::vec2& min, float cell) {
    const std::map<std::string, Sprite>::const_iterator sprite = sprites_.find(colour);
    if (sprite == sprites_.end()) {
        return;
    }
    screen_->canvas().rect(min, min + glm::vec2(cell, cell), sprite->second.uv0, sprite->second.uv1, white, pieces_);
}

/**
 **/
void TetrisRenderer::drawPanel(const Layout& metrics) {
    const GameBoard* board = scene_->board();
    const v3d::ui::paint::ComponentRenderer& hud = screen_->components();
    const float line = hud.hud(std::string_view()).lineHeight;
    // the panel's blocks, counted in lines from its top
    constexpr float nextLabelRow = 3.0F;
    constexpr float gameOverRow = 8.0F;
    constexpr float debugRow = 10.0F;
    // the preview is drawn a little smaller than the well, so a four wide tetrad fits the
    // panel it was given
    constexpr float previewScale = 0.75F;
    const glm::vec2 panel = metrics.origin + glm::vec2(metrics.cell * (static_cast<float>(board->columns()) + 1.0F), 0.0F);
    v3d::render::realtime::canvas::Canvas* canvas = &screen_->canvas();

    hud.hud(canvas, { "SCORE", boost::lexical_cast<std::string>(scene_->score()) }, { .at = panel });

    const v3d::type::geometry::Bound2D next = hud.hud(canvas, { "NEXT" }, { .at = panel + glm::vec2(0.0F, line * nextLabelRow) });
    drawTetrad(board->nextTetrad(), next.position() + glm::vec2(0.0F, next.size().y + (line * 0.5F)), metrics.cell * previewScale);

    if (board->over()) {
        hud.hud(canvas, { "GAME OVER" }, { .at = panel + glm::vec2(0.0F, line * gameOverRow) });
    }

    if (scene_->debug()) {
        const Tetrad current = board->currentTetrad();
        const Tetrad::PositionType position = current.position();
        const std::string state =
            boost::lexical_cast<std::string>(position.first) + "," + boost::lexical_cast<std::string>(position.second) +
            " " + boost::lexical_cast<std::string>(current.width()) + "x" + boost::lexical_cast<std::string>(current.height());
        hud.hud(canvas, { state }, { .at = panel + glm::vec2(0.0F, line * debugRow) });
    }
}
