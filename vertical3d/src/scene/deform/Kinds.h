/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform {

/**
 * The kinds of deformer a scene can hold, in the order they were added. No two share a name.
 **/
class Kinds final {
 public:
    /**
     * Add a kind.
     *
     * @throws std::invalid_argument for an empty pointer, or a name another kind has
     **/
    void add(const boost::shared_ptr<const Kind>& kind);

    /**
     * @return the kind of that name, or an empty pointer
     **/
    boost::shared_ptr<const Kind> named(const std::string& name) const;

 private:
    std::vector<boost::shared_ptr<const Kind>> kinds_;
};

};  // namespace v3d::editor::scene::deform
