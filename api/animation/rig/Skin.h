/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace v3d::animation::rig {

/**
 * A set of attachments for the slots' names, and the joints and constraints that exist only while
 * it is shown.
 **/
struct Skin final {
    std::string name;

    /**
     * The attachment each slot shows for each of its names, keyed by the slot and the index
     * into its names, and indexing the rig's attachments.
     **/
    std::map<std::pair<std::uint16_t, std::uint16_t>, std::uint32_t> attachments;

    /**
     * The joints the skin owns. A joint some skin owns is left out, with every joint below it,
     * while a skin that does not own it is shown.
     **/
    std::vector<std::uint16_t> joints;

    /**
     * The constraints the skin owns, indexing the rig's. A constraint some skin owns does not solve
     * while a skin that does not own it is shown.
     **/
    std::vector<std::uint16_t> constraints{};
};

};  // namespace v3d::animation::rig
