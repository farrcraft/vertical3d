/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Picker.h"

#include <algorithm>
#include <cmath>

#include <glm/vec3.hpp>

namespace v3d::ui::immediate {

glm::vec3 Picker::toHsv(const glm::vec3& colour, const glm::vec3& before) {
    const float most = std::max({ colour.r, colour.g, colour.b });
    const float least = std::min({ colour.r, colour.g, colour.b });
    const float span = most - least;
    if (most <= 0.0F) {
        // black has neither a hue nor a saturation
        return { before.x, before.y, most };
    }
    if (span <= 0.0F) {
        return { before.x, 0.0F, most };
    }
    float sector = 0.0F;
    if (most == colour.r) {
        sector = (colour.g - colour.b) / span;
    } else if (most == colour.g) {
        sector = ((colour.b - colour.r) / span) + GREEN;
    } else {
        sector = ((colour.r - colour.g) / span) + BLUE;
    }
    return { (sector < 0.0F ? sector + SECTORS : sector) * SECTOR, span / most, most };
}

glm::vec3 Picker::toRgb(const glm::vec3& hsv) {
    // each channel is the value less a part of the saturation, which depends on how far round the
    // circle the hue is from the channel's own
    const auto channel = [&hsv](float own) {
        const float turn = std::fmod((hsv.x / SECTOR) - own + SECTORS, SECTORS);
        const float away = std::min(turn, SECTORS - turn);
        // whole for one part either side of the channel's own hue, and gone by two
        return hsv.z - (hsv.z * hsv.y * std::clamp(away - 1.0F, 0.0F, 1.0F));
    };
    return { channel(0.0F), channel(GREEN), channel(BLUE) };
}

};  // namespace v3d::ui::immediate
