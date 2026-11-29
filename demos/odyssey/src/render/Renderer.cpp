/*
 * The Untitled Adventure / Odyssey
 * Copyright (c) 2026 Joshua Farr (josh@farrcraft.com)
 */

#include "Renderer.h"

#include <api/asset/Manager.h>
#include <api/asset/media/kind/Image.h>
#include <api/grid/Sight.h>
#include <api/grid/TileCoord.h>
#include <api/grid/TileGrid.h>
#include <api/log/Logger.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/shell/Shell.h>
#include <api/ui/shell/Screen.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>
#include <api/render/realtime/renderer/Quad.h>
#include <demos/odyssey/src/engine/Player.h>
#include <demos/odyssey/src/engine/Unit.h>
#include <demos/odyssey/src/tile/Map.h>
#include <demos/odyssey/src/tile/Tile.h>
#include <demos/odyssey/src/tile/World.h>

#include <cstddef>
#include <expected>
#include <string>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace odyssey::render {

glm::vec4 Renderer::tileColour(odyssey::tile::Kind kind) {
    switch (kind) {
    case odyssey::tile::Kind::Wall:
        return wallColour;
    case odyssey::tile::Kind::Crate:
        return crateColour;
    default:
        return floorColour;
    }
}

/**
 **/
Renderer::Renderer(const boost::shared_ptr<v3d::log::Logger>& logger, entt::registry* registry, v3d::shell::Shell* shell) :
    logger_(logger),
    registry_(registry),
    shell_(shell),
    engine_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::start(const boost::shared_ptr<v3d::window::Window>& window,
    const boost::shared_ptr<v3d::asset::Manager>& assetManager) {
    if (std::expected<void, v3d::type::Failure> initialized = engine_.initialize(window); !initialized) {
        return initialized;
    }
    engine_.clearColour(clearColour);

    // after the engine is initialized, because the screen's atlas is uploaded through it
    shell_->present(&engine_, v3d::shell::Shell::game());
    screen_ = shell_->screen();

    const std::expected<boost::shared_ptr<v3d::asset::media::kind::Image>, v3d::type::Failure> asset =
        assetManager->load<v3d::asset::media::kind::Image>(spriteName);
    if (!asset || !(*asset)->image()) {
        // sprite_ stays unset, and an unset handle draws with the renderer's white texture, so the
        // player is drawn as a plain white square
        logger_->get()->warn("the player sprite is missing, so it is drawn untextured: {}",
            asset ? "it holds no image" : asset.error().reason);
        return {};
    }
    const std::expected<v3d::render::realtime::resource::TextureHandle, v3d::type::Failure> sprite = engine_.textures()->texture((*asset)->image());
    if (!sprite) {
        logger_->get()->warn("the player sprite is drawn untextured: {}", sprite.error().describe());
        return {};
    }
    sprite_ = *sprite;
    return {};
}

/**
 **/
void Renderer::player(const boost::shared_ptr<odyssey::engine::Player>& player) {
    player_ = player;
}

/**
 **/
void Renderer::world(const boost::shared_ptr<odyssey::tile::World>& world) {
    world_ = world;
}

/**
 **/
void Renderer::shutdown() {
    engine_.shutdown();
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::draw() {
    if (const std::expected<bool, v3d::type::Failure> begun = screen_->begin(shell_->ui().get()); !begun || !*begun) {
        return begun.transform([](bool) {});
    }

    const v3d::grid::TileCoord topLeft = view();
    drawWorld(topLeft);
    drawPlayer(topLeft);

    shell_->draw();

    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass =
        engine_.frame()->pass(v3d::render::realtime::WindowRenderer::colourPass);
    engine_.quads()->submit(screen_->canvas(), pass.get());

    return engine_.renderFrame();
}

/**
 **/
v3d::grid::TileCoord Renderer::view() const {
    v3d::grid::TileCoord player{0, 0};
    if (player_ != nullptr) {
        const v3d::grid::TileCoord* position = registry_->try_get<v3d::grid::TileCoord>(player_->entity());
        if (position != nullptr) {
            player = *position;
        }
    }
    if (!world_) {
        return v3d::grid::TileCoord{0, 0};
    }
    return world_->view(player,
        v3d::grid::TileCoord{odyssey::engine::unit::screen_tile_width, odyssey::engine::unit::screen_tile_height});
}

/**
 **/
void Renderer::drawWorld(v3d::grid::TileCoord view) {
    if (!world_) {
        return;
    }
    for (std::size_t region = 0; region < world_->regions(); region++) {
        const boost::shared_ptr<const odyssey::tile::Map> map = world_->map(region);
        if (!map) {
            continue;
        }
        const v3d::grid::Sight& sight = world_->sight(region);
        const v3d::grid::TileGrid& grid = *map->grid();
        for (int y = 0; y < grid.height(); y++) {
            for (int x = 0; x < grid.width(); x++) {
                const v3d::grid::TileCoord tile{x, y};
                // the region's own tile plus the region's corner is the world tile
                const v3d::grid::TileCoord placed = world_->world(region, tile);
                const int column = placed.x - view.x;
                const int row = placed.y - view.y;
                if (column < 0 || row < 0 || column >= odyssey::engine::unit::screen_tile_width ||
                    row >= odyssey::engine::unit::screen_tile_height) {
                    continue;
                }
                glm::vec4 colour = tileColour(map->kind(tile));
                if (!sight.visible(tile)) {
                    if (!sight.remembered(tile)) {
                        continue;
                    }
                    colour = glm::vec4(glm::vec3(colour) * rememberedLight, colour.a);
                }
                drawTile(column, row, colour);
            }
        }
    }
}

/**
 **/
void Renderer::drawTile(int column, int row, const glm::vec4& colour) {
    const glm::vec2 min(
        static_cast<float>(column * odyssey::engine::unit::tile_width) + tileGap,
        static_cast<float>(row * odyssey::engine::unit::tile_height) + tileGap);
    const glm::vec2 max = min + glm::vec2(
        static_cast<float>(odyssey::engine::unit::tile_width) - (2.0F * tileGap),
        static_cast<float>(odyssey::engine::unit::tile_height) - (2.0F * tileGap));
    screen_->canvas().rect(min, max, colour);
}

/**
 **/
void Renderer::drawPlayer(v3d::grid::TileCoord view) {
    if (!player_) {
        return;
    }
    const v3d::grid::TileCoord* position =
        registry_->try_get<v3d::grid::TileCoord>(player_->entity());
    if (position == nullptr) {
        return;
    }

    // the position is a world tile. The canvas is in pixels with its origin at the top left,
    // and view is the world tile drawn at that corner
    const glm::vec2 min(
        static_cast<float>((position->x - view.x) * odyssey::engine::unit::tile_width),
        static_cast<float>((position->y - view.y) * odyssey::engine::unit::tile_height));
    const glm::vec2 max = min + glm::vec2(
        static_cast<float>(odyssey::engine::unit::tile_width),
        static_cast<float>(odyssey::engine::unit::tile_height));

    screen_->canvas().rect(min, max, glm::vec2(0.0F, 0.0F), glm::vec2(1.0F, 1.0F), white, sprite_);
}

};  // namespace odyssey::render
