/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Controller.h"

#include <api/asset/media/Loaders.h>
#include <api/engine/Engine.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/type/Failure.h>
#include <api/ui/shell/GameMenu.h>

#include <expected>
#include <random>
#include <string>

#include "Tetrad.h"
#include "TetrisScene.h"
#include "Renderer.h"

#include <boost/make_shared.hpp>

Controller::Controller(const std::string& path) :
    v3d::engine::Engine(path),
    shell_(this, { .menu = true, .statistics = "tetris::toggleStatistics" }) {
    commands().addPress("tetris::debugMode", [this]() {
        scene_->debug(!scene_->debug());
        scene_->board()->debug(scene_->debug());
    });

    // a play command acts on a held key's repeats too, so a piece keeps sliding while its key
    // is down. Play commands do nothing once the game is over
    auto play = [this](const std::string& name, const v3d::event::Commands::Handler& action) {
        commands().add(name, [this, action](const v3d::event::Event& event) {
            if (!scene_->board()->over()) {
                action(event);
            }
        });
    };
    play("tetris::movePieceLeft", [this](const v3d::event::Event&) { slide(-1); });
    play("tetris::movePieceRight", [this](const v3d::event::Event&) { slide(1); });
    play("tetris::rotatePieceCW", [this](const v3d::event::Event&) { rotate(Tetrad::CLOCKWISE); });
    play("tetris::rotatePieceCCW", [this](const v3d::event::Event&) { rotate(Tetrad::COUNTERCLOCKWISE); });
    play("tetris::dropPiece", [this](const v3d::event::Event& event) {
        scene_->board()->dropTetrad(event.repeat());
    });

    // what the menu's items send, which run while the menu has the game paused
    commands().addPress("ui::newGame", [this]() {
        scene_->reset();
        shell_.menu()->toggle();
    }, v3d::event::Commands::Paused::Runs);
}

std::expected<void, v3d::type::Failure> Controller::start() {
    window()->caption("Tetris!");
    v3d::asset::media::registerLoaders(*assets(), logger());

    if (std::expected<void, v3d::type::Failure> started = shell_.start(); !started) {
        return started;
    }

    // each game draws its pieces from a seed of its own
    std::random_device entropy;
    scene_ = boost::make_shared<TetrisScene>(logger(), entropy());
    if (std::expected<void, v3d::type::Failure> loaded = scene_->load(assets()); !loaded) {
        return loaded;
    }

    const boost::shared_ptr<v3d::window::Window> win = window();
    renderer_ = boost::make_shared<TetrisRenderer>(logger(), &shell_);
    if (std::expected<void, v3d::type::Failure> started = renderer_->start(win, assets()); !started) {
        return started;
    }
    renderer_->scene(scene_);

    // TetrisScene::resize() ignores the size. TetrisRenderer::layout() places the well from the
    // canvas size on every frame
    renderer_->resize(window()->width(), window()->height());

    scene_->reset();

    return {};
}

/**
 **/
bool Controller::simulate(float step) {
    if (!v3d::engine::Engine::simulate(step)) {
        return false;
    }
    scene_->tick(step);
    return true;
}

std::expected<void, v3d::type::Failure> Controller::render() {
    return renderer_->draw();
}

/**
 **/
bool Controller::release() {
    // the shell waits for the device, and the screen draws through the renderer, so it goes first
    shell_.release();
    if (renderer_) {
        // the device has to be idle before the window it presents to is destroyed
        renderer_->shutdown();
    }
    return true;
}

/**
 **/
void Controller::slide(int columns) {
    GameBoard* board = scene_->board();
    Tetrad& piece = board->currentTetrad();
    const Tetrad::PositionType position = piece.position();

    if (board->fits(piece, glm::ivec2(static_cast<int>(position.first) + columns, static_cast<int>(position.second)))) {
        piece.move(columns, 0);
    }
}

/**
 **/
void Controller::rotate(Tetrad::RotationDirection direction) {
    GameBoard* board = scene_->board();
    Tetrad& piece = board->currentTetrad();
    if (!piece.initialized()) {
        return;
    }

    Tetrad turned = piece;
    turned.rotate(direction);

    const Tetrad::PositionType position = piece.position();
    const int row = static_cast<int>(position.second);
    const int column = static_cast<int>(position.first);
    const int kicks[] = { 0, -1, 1, -2, 2 };
    for (const int kick : kicks) {
        if (board->fits(turned, glm::ivec2(column + kick, row))) {
            turned.position(Tetrad::PositionType(static_cast<unsigned int>(column + kick), position.second));
            piece = turned;
            return;
        }
    }
}
