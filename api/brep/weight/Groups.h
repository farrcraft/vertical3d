/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::brep::weight {

/**
 * @return the place of the group of a name in BRep::groups(), or nothing when there is none
 **/
std::optional<Index> groupNamed(const BRep& mesh, std::string_view name);

/**
 * Add a group after the others, with no point in it.
 *
 * @return the group's place, or why there is none: the name is empty or another group's
 **/
[[nodiscard]] std::expected<Index, v3d::type::Failure> addGroup(BRep& mesh, const std::string& name);

/**
 * Give a group another name. Its points stay in it.
 *
 * @return nothing, or why it keeps its name: the mesh has no such group, or the name is empty or
 *         another group's
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> renameGroup(BRep& mesh, Index group, const std::string& name);

/**
 * Put the groups in another order. Each point stays in its groups.
 *
 * @param mesh the mesh to change
 * @param order every group once: the group at entry i goes to place i
 * @return nothing, or why the order is kept: a group is missing, repeated or not one the mesh has,
 *         or the WEIGHTS attribute does not hold weights
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> reorderGroups(BRep& mesh, const std::vector<Index>& order);

/**
 * Take a group out, and every point out of it. The other weights of its points are unchanged. The
 * groups after it are renumbered, and points stay in theirs. The WEIGHTS attribute goes with the
 * last group.
 *
 * @return nothing, or why it stays: the mesh has no such group, or the WEIGHTS attribute does not
 *         hold weights
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> removeGroup(BRep& mesh, Index group);

/**
 * A name with its side turned from left to right, or right to left.
 *
 * The side is the first word that is l, left, r or right, in small letters, in capitals or with a
 * first capital. The word that replaces it is written the same way. A word is a run of letters. It
 * ends at anything else, and before a capital that follows a small letter. A single letter before a
 * digit is not a side. The opposite of arm.L is arm.R, that of LeftFoot is RightFoot, and upright
 * has none.
 *
 * @return the opposite name, or nothing for a name with no side
 **/
std::optional<std::string> oppositeOf(std::string_view name);

};  // namespace v3d::brep::weight
