/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>

#include <cstddef>
#include <string>
#include <vector>

namespace v3d::interchange::skin {

/**
 * Which nodes wear a skin that a writer can write: one of the scene's that fits the node's mesh.
 *
 * @param scene the scene whose nodes and skins are read
 * @param most the most joints the format holds in one skin
 * @param notes gains a line for each skin a node cannot wear, each skin no node wears, and each
 *        mesh with influences that no node holds with a skin
 * @return whether each of the scene's nodes wears one
 **/
std::vector<bool> wearers(const Scene& scene, std::size_t most, std::vector<std::string>* notes);

};  // namespace v3d::interchange::skin
