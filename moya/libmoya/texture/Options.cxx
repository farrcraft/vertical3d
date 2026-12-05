/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/texture/Options.h>

#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::moya::texture {

Options optionsOf(const scene::Scene & scene) {
    Options out;
    out.searchPath = scene::directoriesOf(scene::option(scene, "textureSearchPath").stringArray().front());
    out.memory = static_cast<std::size_t>(std::max(scene::option(scene, "textureMemory").integerArray().front(), 0)) * kKilobyte;
    out.directory = scene::option(scene, "textureDirectory").stringArray().front();
    return out;
}

};  // namespace v3d::moya::texture
