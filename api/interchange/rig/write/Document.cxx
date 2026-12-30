/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <cstddef>
#include <string_view>
#include <utility>

#include <boost/json.hpp>

namespace v3d::interchange::rig::write {

namespace {

boost::json::object& objectAt(boost::json::object* holder, std::string_view key) {
    boost::json::value& value = (*holder)[key];
    return value.is_object() ? value.as_object() : value.emplace_object();
}

};  // namespace

std::size_t Document::add(std::string_view list, boost::json::object made) {
    boost::json::value& value = (*root)[list];
    boost::json::array& all = value.is_array() ? value.as_array() : value.emplace_array();
    all.push_back(std::move(made));
    return all.size() - 1;
}

std::size_t Document::addNode(boost::json::object node, const std::size_t* above) {
    const std::size_t index = nodes->size();
    nodes->push_back(std::move(node));
    if (above == nullptr) {
        roots->emplace_back(index);
        return index;
    }
    boost::json::value& children = (*nodes)[*above].as_object()["children"];
    (children.is_array() ? children.as_array() : children.emplace_array()).emplace_back(index);
    return index;
}

boost::json::object& Document::extensionOf(std::size_t node, std::string_view name) {
    extensions.emplace(name);
    return objectAt(&objectAt(&(*nodes)[node].as_object(), "extensions"), name);
}

};  // namespace v3d::interchange::rig::write
