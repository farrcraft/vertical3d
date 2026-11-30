/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "TetrisScene.h"

#include <api/asset/Manager.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>

TetrisScene::TetrisScene(const boost::shared_ptr<v3d::log::Logger>& logger, uint64_t seed) :
    board_(logger, seed), debug_(false) {
}

std::expected<void, v3d::type::Failure> TetrisScene::load(const boost::shared_ptr<v3d::asset::Manager>& assetManager) {
    return board_.load(assetManager);
}

void TetrisScene::resize(int /* width */, int /* height */) {
}

GameBoard * TetrisScene::board() {
    return &board_;
}

void TetrisScene::reset() {
    board_.reset();
}

void TetrisScene::tick(float step) {
    board_.update(step);
}

unsigned int TetrisScene::score() const {
    return board_.score();
}

bool TetrisScene::debug() const {
    return debug_;
}

void TetrisScene::debug(bool dbg) {
    debug_ = dbg;
}
