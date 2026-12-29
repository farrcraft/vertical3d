/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinnedNormals.h"

#include <pxr/base/arch/env.h>
#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>

#include "Hushed.h"

namespace v3d::moya {

void skinNormals() {
    const char * const variable = "USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS";
    if (PXR_NS::ArchHasEnv(variable)) {
        return;
    }
    // it is overwritten since on Windows ArchSetEnv() otherwise leaves a missing variable unset
    PXR_NS::ArchSetEnv(variable, "1", true);
    // OpenUSD warns on stderr of each variable that is not at its default, as it loads the library
    // that reads it. The user did not set this one. A plugin that fails to load here fails again,
    // and says why, when the scene index is made
    if (const PXR_NS::PlugPluginPtr plugin = PXR_NS::PlugRegistry::GetInstance().GetPluginWithName("usdSkelImaging")) {
        const Hushed hushed;
        plugin->Load();
    }
}

};  // namespace v3d::moya
