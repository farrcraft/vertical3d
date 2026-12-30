/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>

#include <cstdint>
#include <optional>
#include <set>

#include "Source.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::order {

/**
 * The setup draw order, which a figure has at rest.
 **/
class SetupOrder final : public Source {
 public:
    explicit SetupOrder(const boost::shared_ptr<document::Document>& document);

    Order read(const scene::item::flat::Figure& figure) const override;
    std::optional<LiveChange::Step> change(const boost::shared_ptr<scene::item::flat::Figure>& figure, const Order& order,
        const std::set<std::int64_t>& slots) const override;

 private:
    boost::shared_ptr<document::Document> document_;
};

};  // namespace v3d::editor::control::figure::order
