/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace v3d::moya::bench {

/** A number written to a count of decimal places. **/
inline std::string fixed(double value, int places) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(places) << value;
    return out.str();
}

/**
 * A rate written to a count of decimal places, or to as many more as show two significant digits.
 * A rate above zero is therefore never written as zero, however slow the machine was.
 **/
inline std::string rated(double value, int places) {
    if (!std::isfinite(value) || value <= 0.0) {
        return fixed(value, places);
    }
    // the place of the first significant digit, counted from the point, and the one after it
    const int second = 1 - static_cast<int>(std::floor(std::log10(value)));  // checked: a double's exponent is within an int
    return fixed(value, std::max(places, second));
}

};  // namespace v3d::moya::bench
