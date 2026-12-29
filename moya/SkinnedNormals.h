/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya {

/**
 * Has OpenUSD bend a mesh's own normals with its points, where a skeleton or a blend shape bends
 * the mesh. OpenUSD otherwise takes the normals away, and a mesh whose flat faces share points
 * loses its hard edges.
 *
 * OpenUSD reads this from the environment variable `USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS`, as
 * it loads its plugin for skeletons. The variable is set for this process, and the plugin loaded.
 * A variable that is already set keeps its value, and nothing is done.
 *
 * It is called once a stage is open, since OpenUSD may add the variables of the file
 * `PIXAR_TF_ENV_SETTING_FILE` names to the environment until then. It is called before anything
 * makes a scene index, which loads the plugin. No other thread may read the environment or write
 * to stderr meanwhile.
 **/
void skinNormals();

};  // namespace v3d::moya
