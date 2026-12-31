/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * The frame of a layer from before a read and from after it, which holds the first.
 **/
struct Growth final {
    image::Frame before;
    image::Frame after;
};

/**
 * Change what shows the layers whose frames grew, so that their paint stays where it is.
 *
 * A region is made larger and is moved, by its own angle and scale. A mesh gets a copy of its
 * geometry with other UVs, and its points stay. Each follows the image it shows at rest.
 *
 * @param grown each layer that grew, by the id of its part
 * @param notes gains a line for each attachment that cannot follow an image it shows. That is an
 *        image of a sequence that did not grow as the one at rest did, and one of a linked mesh
 *        that did not grow as its source's did
 **/
void follow(const std::map<std::int64_t, Growth>& grown, item::flat::Setup* setup, std::vector<std::string>* notes);

};  // namespace v3d::editor::scene::exchange::painted::again
