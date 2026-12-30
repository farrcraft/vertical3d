/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kinds.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform {

/**
 **/
void Kinds::add(const boost::shared_ptr<const Kind>& kind) {
    if (!kind) {
        throw std::invalid_argument("an empty kind of deformer was added");
    }
    if (named(kind->name())) {
        throw std::invalid_argument("two kinds of deformer are named " + kind->name());
    }
    kinds_.push_back(kind);
}

/**
 **/
boost::shared_ptr<const Kind> Kinds::named(const std::string& name) const {
    const auto found = std::ranges::find_if(kinds_, [&name](const boost::shared_ptr<const Kind>& each) { return each->name() == name; });
    return found == kinds_.end() ? boost::shared_ptr<const Kind>() : *found;
}

};  // namespace v3d::editor::scene::deform
