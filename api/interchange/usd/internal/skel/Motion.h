/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <map>
#include <utility>

namespace v3d::interchange::usd::internal::skel {

/**
 * How the nodes of a scene are keyed. The scene keeps its channels while this reads them.
 **/
class Motion final {
 public:
    explicit Motion(const Scene& scene);

    /**
     * The first channel with a value for each of its times that keys a node's part, or nothing
     * when none does.
     **/
    const Channel* channelOf(std::size_t node, Channel::Path path) const;

    /**
     * @return whether a node's placement is keyed
     **/
    bool keyed(std::size_t node) const;

    /**
     * A node's placement at a time in seconds, which is its placement at rest where it is not
     * keyed.
     **/
    v3d::type::Transform placementAt(std::size_t node, float seconds) const;

 private:
    const Scene& scene_;
    std::map<std::pair<std::size_t, Channel::Path>, std::size_t> channels_;
};

};  // namespace v3d::interchange::usd::internal::skel
