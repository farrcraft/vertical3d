/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>

#include "BRep.h"
#include "Index.h"

namespace v3d::brep {

/**
 * The material slot a face is in.
 *
 * @return the slot's place in BRep::slots(), or nothing for a face in no slot, or one the mesh does
 *         not hold
 **/
std::optional<Index> slotOf(const BRep& mesh, Index face);

/**
 * Add a material slot after the others, with no face in it. A face whose number named no slot
 * is given NO_SLOT, so it does not fall into the new one.
 *
 * @return the slot's place, or why there is none: the name is empty or another slot's, or the
 *         MATERIAL attribute is not an Int on faces
 **/
[[nodiscard]] std::expected<Index, v3d::type::Failure> addSlot(BRep& mesh, const std::string& name);

/**
 * Give a material slot another name. Its faces stay in it.
 *
 * @return nothing, or why it keeps its name: the mesh has no such slot, or the name is empty or
 *         another slot's
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> renameSlot(BRep& mesh, Index slot, const std::string& name);

/**
 * Take a material slot out. Its faces are then in no slot, and the faces of each slot after it are
 * renumbered, so they stay in theirs. The MATERIAL attribute goes with the last slot.
 *
 * @return nothing, or why it stays: the mesh has no such slot, or the MATERIAL attribute is not an
 *         Int on faces
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> removeSlot(BRep& mesh, Index slot);

};  // namespace v3d::brep
