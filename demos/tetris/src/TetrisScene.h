/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include "GameBoard.h"

#include <expected>

#include <boost/shared_ptr.hpp>

class TetrisScene {
 public:
    explicit TetrisScene(const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * Read what the board needs before it can be played.
     * @return false when the tetrad shapes could not be read
     */
    [[nodiscard]] std::expected<void, v3d::type::Failure> load(const boost::shared_ptr<v3d::asset::Manager>& assetManager);

    /**
     * Advance the board by one simulation step.
     * @param step seconds, the unit the fall rate is expressed against
     */
    void tick(float step);
    void resize(int width, int height);

    /**
     * Start a new game on an empty board.
     */
    void reset();

    GameBoard * board();

    /**
     * @return the score of the game in progress
     */
    unsigned int score() const;

    /**
     * Whether the game is paused. A paused game still draws, but its board does not fall.
     */
    bool paused() const;
    void pause(bool paused);

    bool debug() const;
    void debug(bool dbg);

 private:
    GameBoard board_;
    bool paused_;
    bool debug_;
};
