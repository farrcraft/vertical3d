/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include <boost/json.hpp>
// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

/*
 * What the writer adds to a file to hold a skin that glTF states another way, each under a name in
 * the extras of what was added. The reader takes them out again, and only from a file that says the
 * writer made it, since another tool may keep the extras and renumber what they name.
 */
namespace v3d::interchange::gltf::internal {

/**
 * On a node: it holds no part of the scene, and is there to be the parent of what is beneath it.
 **/
inline constexpr std::string_view GENERATED = "vertical3d:generated";

/**
 * On a node: the index of the node whose mesh and skin it holds.
 **/
inline constexpr std::string_view HOLDS = "vertical3d:holds";

/**
 * On a skin: the place among its joints of the one that stands for the node that holds the mesh,
 * and moves the points that have no influence.
 **/
inline constexpr std::string_view STILL = "vertical3d:still";

/**
 * On a skin: the place among its joints of the first that is there for the constraints of the file
 * and is none of the scene's skin. Each joint after it is another.
 **/
inline constexpr std::string_view ADDED = "vertical3d:added";

/**
 * @return whether the writer made a file
 **/
bool madeByWriter(const cgltf_data& data);

/**
 * @return the index some extras give under a name, or nothing when they give none
 **/
std::optional<std::size_t> markedIndex(const cgltf_extras& extras, std::string_view name);

/**
 * @return whether some extras hold a name with the value true
 **/
bool marked(const cgltf_extras& extras, std::string_view name);

};  // namespace v3d::interchange::gltf::internal
