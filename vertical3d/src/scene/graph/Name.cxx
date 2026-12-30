/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Name.h"

#include <cstddef>
#include <string>

#include <boost/container_hash/hash.hpp>

namespace v3d::editor::scene::graph {

/**
 **/
std::string Name::describe() const {
    return item == 0 ? "\"" + value + "\"" : "\"" + value + "\" of item " + std::to_string(item);
}

/**
 **/
std::size_t Name::Hash::operator()(const Name& name) const noexcept {
    std::size_t seed = 0;
    boost::hash_combine(seed, name.item);
    boost::hash_combine(seed, name.value);
    return seed;
}

};  // namespace v3d::editor::scene::graph
