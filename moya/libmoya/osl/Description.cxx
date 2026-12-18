/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Description.h>

#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>

namespace v3d::moya::osl {

namespace {

/** The floats of a matrix. **/
constexpr std::uint32_t kMatrixFloats = 16;

};  // namespace

std::uint32_t floatsOf(const std::string & type) {
    if (type == "float" || type == "int") {
        return 1U;
    }
    if (type == "color" || type == "point" || type == "vector" || type == "normal") {
        return 3U;
    }
    return type == "matrix" ? kMatrixFloats : 0U;
}

std::string textOf(const Description & description) {
    std::ostringstream out;
    // every bit of each value, so values of any difference give another text
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (const Description::Layer & layer : description.layers) {
        out << "layer " << layer.shader << ' ' << layer.name << '\n';
        for (const Description::Value & value : layer.values) {
            out << "  " << value.type << '[' << value.length << "] " << value.name;
            for (const float number : value.floats) {
                out << ' ' << number;
            }
            for (const std::int32_t number : value.integers) {
                out << ' ' << number;
            }
            for (const std::string & text : value.strings) {
                out << " \"" << text << '"';
            }
            out << '\n';
        }
    }
    for (const Description::Link & link : description.links) {
        out << "link " << link.from << '.' << link.output << ' ' << link.to << '.' << link.input << '\n';
    }
    for (const Description::Input & input : description.inputs) {
        out << "input " << input.layer << '.' << input.parameter << ' ' << input.type << '\n';
    }
    for (const Description::Output & output : description.outputs) {
        out << "output " << output.layer << '.' << output.parameter << '\n';
    }
    if (description.closures) {
        out << "closures\n";
    }
    if (description.displaces) {
        out << "displaces\n";
    }
    return out.str();
}

};  // namespace v3d::moya::osl
