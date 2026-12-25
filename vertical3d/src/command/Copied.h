/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <map>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * What duplicate() has copied so far, by what each copy was made from.
 **/
struct Copied final {
    std::map<unsigned int, boost::shared_ptr<scene::item::Item>> copies{};     /**< each copy, by its original's id **/
    std::map<std::int64_t, std::int64_t> ids{};     /**< each copy's document id, by its original's **/
    std::int64_t next = 0;                          /**< the document id the next record is given **/
};

};  // namespace v3d::editor::command
