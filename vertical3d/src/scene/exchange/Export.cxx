/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Export.h"

#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Exporter.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>

#include <boost/filesystem/operations.hpp>

namespace v3d::editor::scene::exchange {

Export exportScene(const Scene& scene, const Baking& baking, const Locate& locate) {
    const Locate here = [](const std::string& path) { return boost::filesystem::absolute(path).generic_string(); };
    return Exporter(scene, baking, locate ? locate : here).run();
}

};  // namespace v3d::editor::scene::exchange
