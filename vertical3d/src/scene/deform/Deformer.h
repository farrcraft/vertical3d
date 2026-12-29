/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

#include "Kind.h"
#include "Skinning.h"
#include "wrap/Binding.h"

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
    Skinning skinning{};                    /**< what a Skin follows. Other kinds do not read it **/
    std::string target{};                   /**< the target of the geometry a Blend adds, or empty for none. Other kinds do not read it **/
    std::int64_t item = 0;                  /**< the document id of the item a kind that refers() bends by, or 0 for none. Other kinds do not read it **/
    boost::shared_ptr<const wrap::Binding> binding{};   /**< what binds a kind that wraps() to the item, or null. Other kinds do not read it **/

    /**
     * Two deformers bound alike by two bindings are not equal. A copy shares its original's.
     **/
    bool operator==(const Deformer& other) const = default;
};

};  // namespace v3d::editor::scene::deform
