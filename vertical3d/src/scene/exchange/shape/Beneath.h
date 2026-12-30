/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Bending.h>
#include <vertical3d/src/scene/exchange/Deformed.h>
#include <vertical3d/src/scene/exchange/Skinned.h>

namespace v3d::editor::scene::exchange::shape {

/**
 * How long a unit offset has to be after a skin to be turned back through it. The skin squashes a
 * shorter one, and an offset turned back is therefore at most four times as long.
 *
 * It is measured on a point halfway between two joints that twist, with a shape that comes in as
 * they do. Past 149 degrees, where an offset across the twist is 0.27 as long, one turned back is
 * further from its place on the way than one left out.
 **/
constexpr double FLAT = 0.25;

/**
 * Take a skin from the end of a mesh item's deformers, and put the blend shapes that run after it
 * beneath it.
 *
 * The geometry is the item's own when no blend shape runs after the skin. Otherwise it is a copy
 * with another target for each that does. That is the offsets which the skin, as the file holds it,
 * turns into those of the shape's own target at the frame where its weight is furthest from zero,
 * or the first of several. A point's offset has no part in a direction the skin squashes there.
 *
 * @param bending the item's deformers, the skin among them
 * @return the deformers with the skin off, and the geometry they bend
 **/
Bending::Bent beneath(const Bending& bending, const Skinned& skinned, const Baking& baking);

/**
 * The furthest a point of a mesh as it was written is, at any frame, from where the editor shows
 * it. It is in the scene's unit.
 *
 * @param bending the item's deformers, the skin among them
 * @param written what was made of the deformers beneath the skin
 * @param rate the frames a second of the written keys
 **/
float furthest(Bending* bending, const Skinned& skinned, const Deformed& written, const Baking& baking, float rate);

};  // namespace v3d::editor::scene::exchange::shape
