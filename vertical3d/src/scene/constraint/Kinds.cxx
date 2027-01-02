/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kinds.h"

#include <algorithm>
#include <string>
#include <vector>

#include "Aim.h"
#include "Ik.h"
#include "Kind.h"
#include "Parent.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
const std::vector<boost::shared_ptr<const Kind>>& kinds() {
    static const std::vector<boost::shared_ptr<const Kind>> every{ boost::make_shared<Ik>(), boost::make_shared<Aim>(), boost::make_shared<Parent>() };
    return every;
}

/**
 **/
boost::shared_ptr<const Kind> kindNamed(const std::string& name) {
    const auto found = std::ranges::find_if(kinds(), [&name](const boost::shared_ptr<const Kind>& each) { return each->name() == name; });
    return found == kinds().end() ? boost::shared_ptr<const Kind>() : *found;
}

};  // namespace v3d::editor::scene::constraint
