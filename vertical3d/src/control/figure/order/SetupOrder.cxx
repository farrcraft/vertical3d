/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SetupOrder.h"

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>

#include <cstdint>
#include <optional>
#include <set>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::order {

/**
 **/
SetupOrder::SetupOrder(const boost::shared_ptr<document::Document>& document) :
    document_(document) {
}

/**
 **/
SetupOrder::Order SetupOrder::read(const scene::item::flat::Figure& figure) const {
    return command::figure::order::orderOf(figure);
}

/**
 **/
std::optional<LiveChange::Step> SetupOrder::change(const boost::shared_ptr<scene::item::flat::Figure>& figure, const Order& order,
    const std::set<std::int64_t>& slots) const {
    const command::figure::Change::Subject subject{ .scene = document_->scene(), .figure = figure };
    return LiveChange::stepOf(subject, command::figure::order::setOrder(subject, order, slots));
}

};  // namespace v3d::editor::control::figure::order
