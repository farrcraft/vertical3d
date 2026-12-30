/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Buffer.h"

#include <boost/json.hpp>

namespace v3d::interchange::rig::write {

/**
 * A glTF document being written, as far as figures are added to it. What it points to outlives it.
 **/
struct Document final {
    boost::json::object* root{ nullptr };   /**< the document, all but its nodes **/
    Buffer* buffer{ nullptr };
    boost::json::array* nodes{ nullptr };   /**< its nodes, the scene's first in the scene's order **/
    boost::json::array* roots{ nullptr };   /**< the indices of the nodes at the top of its scene **/
    std::set<std::string> extensions{};     /**< the extensions the figures use **/
    std::vector<std::string> notes{};       /**< what of the figures is left out, one line each **/

    /**
     * Add an object to one of the document's lists, such as its meshes. The list is made for the
     * first.
     *
     * @return the object's index in the list
     **/
    std::size_t add(std::string_view list, boost::json::object made);

    /**
     * Add a node beneath another, or at the top of the scene when it has none above it.
     *
     * @param node the node as glTF holds it
     * @param above the index of the node it is a child of, or null
     * @return the node's index
     **/
    std::size_t addNode(boost::json::object node, const std::size_t* above);

    /**
     * An extension's object on a node, which is made when the node has none.
     **/
    boost::json::object& extensionOf(std::size_t node, std::string_view name);
};

};  // namespace v3d::interchange::rig::write
