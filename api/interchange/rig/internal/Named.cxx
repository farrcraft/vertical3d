/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Named.h"

#include <api/animation/rig/Slot.h>

#include <functional>
#include <map>
#include <string>

namespace v3d::interchange::rig::internal {

const std::map<std::string, v3d::animation::rig::Slot::Blend, std::less<>>& blends() {
    using Blend = v3d::animation::rig::Slot::Blend;
    static const std::map<std::string, Blend, std::less<>> BLENDS{ { "normal", Blend::Normal }, { "additive", Blend::Additive }, { "multiply", Blend::Multiply },
        { "screen", Blend::Screen } };
    return BLENDS;
}

};  // namespace v3d::interchange::rig::internal
