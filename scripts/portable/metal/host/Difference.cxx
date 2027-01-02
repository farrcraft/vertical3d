/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <scripts/portable/metal/host/Difference.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace v3d::trial {

namespace {

/** A float's place among all floats in order, with both zeros at one place. **/
std::int64_t placeOf(float value) {
    std::int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits < 0 ? -static_cast<std::int64_t>(bits & 0x7FFFFFFF) : static_cast<std::int64_t>(bits);
}

double percent(std::size_t part, std::size_t whole) {
    return whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(whole);
}

};  // namespace

Difference Difference::between(const std::vector<float> & cpu, const std::vector<float> & device) {
    Difference out;
    out.count = std::min(cpu.size(), device.size());
    for (std::size_t i = 0; i < out.count; ++i) {
        const bool here = std::isfinite(cpu[i]);
        const bool there = std::isfinite(device[i]);
        if (here != there) {
            ++out.broken;
            continue;
        }
        const std::int64_t apart = here ? std::llabs(placeOf(cpu[i]) - placeOf(device[i])) : 0;
        out.same += apart == 0 ? 1U : 0U;
        out.withinFour += apart <= 4 ? 1U : 0U;
        out.withinSixtyFour += apart <= 64 ? 1U : 0U;
        if (apart > static_cast<std::int64_t>(out.most)) {
            out.most = static_cast<std::uint32_t>(std::min<std::int64_t>(apart, 0xFFFFFFFFLL));
            out.worst = i;
        }
        const float larger = here ? std::max(std::fabs(cpu[i]), std::fabs(device[i])) : 0.0F;
        if (larger >= 1.0e-6F) {
            out.relative = std::max(out.relative, std::fabs(cpu[i] - device[i]) / larger);
        }
    }
    return out;
}

std::string Difference::line(const std::vector<float> & cpu, const std::vector<float> & device) const {
    if (count == 0) {
        return "nothing to compare";
    }
    char text[320];
    std::snprintf(text, sizeof(text), "%.2f%% the same, %.2f%% within 4 ulp, %.2f%% within 64, most %u ulp (%.9g on the CPU, %.9g here), relative %.2g, %zu not finite on one side",
        percent(same, count), percent(withinFour, count), percent(withinSixtyFour, count), most, static_cast<double>(cpu[worst]),
        static_cast<double>(device[worst]), static_cast<double>(relative), broken);
    return text;
}

};  // namespace v3d::trial
