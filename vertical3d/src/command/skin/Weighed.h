/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace v3d::editor::command::skin {

/**
 * What weighing by joints did, and what it could not do.
 **/
struct Weighed final {
    std::size_t weighed = 0;            /**< how many points were weighed **/
    std::size_t unreached = 0;          /**< how many no joint reaches through the mesh **/
    std::vector<std::string> outside{}; /**< the joints that have no part of a bone in the mesh **/

    /**
     * @return what could not be done, as sentences to put after what was, or nothing when all was
     **/
    std::string trouble() const;
};

};  // namespace v3d::editor::command::skin
