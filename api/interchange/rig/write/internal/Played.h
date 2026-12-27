/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include <boost/json.hpp>

#include "Track.h"

namespace v3d::interchange::rig::write::internal {

/**
 * A clip as an animation holds it.
 **/
struct Played final {
    std::vector<Track> tracks{};
    boost::json::object fields{};  /**< the rig's entry in V3D_rig on the animation: its event keys and resets **/

    /**
     * @return whether the reader would find no key of the rig in it
     **/
    bool empty() const {
        return tracks.empty() && fields.empty();
    }
};

};  // namespace v3d::interchange::rig::write::internal
