/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/scene/item/flat/Figure.h>

#include <cstdint>
#include <optional>
#include <set>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::order {

/**
 * The draw order that a panel lists and changes. A panel reads and changes the order only through
 * this, so it can show an order that is held anywhere.
 **/
class Source {
 public:
    using Order = command::figure::order::Order;

    virtual ~Source() = default;
    Source(const Source&) = delete;
    Source& operator=(const Source&) = delete;
    Source(Source&&) = delete;
    Source& operator=(Source&&) = delete;

    /**
     * @return a figure's order as it is now
     **/
    virtual Order read(const scene::item::flat::Figure& figure) const = 0;

    /**
     * Work out a change of a figure's order, and leave the scene as it is.
     *
     * @param slots the ids of the slots that move
     * @return the change, or nothing when the order does not fit the figure
     **/
    virtual std::optional<LiveChange::Step> change(const boost::shared_ptr<scene::item::flat::Figure>& figure, const Order& order,
        const std::set<std::int64_t>& slots) const = 0;

 protected:
    Source() = default;
};

};  // namespace v3d::editor::control::figure::order
