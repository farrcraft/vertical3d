/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace v3d::trial {

/** How far a device's floats lie from the CPU's, counted in representable floats between them. **/
struct Difference {
    std::size_t count { 0 };
    std::size_t same { 0 };
    std::size_t withinFour { 0 };
    std::size_t withinSixtyFour { 0 };
    /** Values that are a number on one side alone. **/
    std::size_t broken { 0 };
    std::uint32_t most { 0 };
    std::size_t worst { 0 };
    /** The largest difference over the larger value, among values of at least a millionth. **/
    float relative { 0.0F };

    static Difference between(const std::vector<float> & cpu, const std::vector<float> & device);

    /** One line that says all of it. **/
    std::string line(const std::vector<float> & cpu, const std::vector<float> & device) const;
};

};  // namespace v3d::trial
