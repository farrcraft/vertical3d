/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lit.h"

#include <vertical3d/src/scene/item/flat/Figure.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure::light {

/**
 **/
Lit::Lit(const boost::shared_ptr<scene::item::flat::Figure>& figure, bool lit) :
    figure_(figure),
    before_(figure->lit()),
    after_(lit) {
}

/**
 **/
void Lit::undo() {
    figure_->lit(before_);
}

/**
 **/
void Lit::redo() {
    figure_->lit(after_);
}

/**
 **/
std::string Lit::name() const {
    return "light figure";
}

/**
 **/
bool Lit::empty() const noexcept {
    return before_ == after_;
}

};  // namespace v3d::editor::command::figure::light
