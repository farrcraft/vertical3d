/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

#include "Kind.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform {

/**
 * One deformer of a mesh item's stack.
 **/
struct Deformer final {
    std::int64_t id = 0;                    /**< unique within the document, and never reused in it **/
    std::string name;                       /**< unique within the stack **/
    boost::shared_ptr<const Kind> kind;
    bool on = true;                         /**< whether it moves the mesh **/
    Kind::Numbers numbers{};                /**< one for each of its kind's settings **/

    bool operator==(const Deformer& other) const = default;
};

};  // namespace v3d::editor::scene::deform
