/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Export.h"

#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Exporter.h>
#include <vertical3d/src/scene/Scene.h>

namespace v3d::editor::scene::exchange {

Export exportScene(const Scene& scene, const Baking& baking) {
    return Exporter(scene, baking).run();
}

};  // namespace v3d::editor::scene::exchange
