/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/tools/displaylight/Shader.h>

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/colour/internal/Processor.h>
#include <OpenColorIO/OpenColorIO.h>

#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

#include <boost/make_shared.hpp>

namespace v3d::colour::tools::displaylight {

namespace {

namespace ocio = OCIO_NAMESPACE;

/** The space the shader takes its light in, by its Color Interop Forum ID. **/
constexpr const char * kSource = "lin_rec709_scene";

/** How many of a table's entries are written on each line. **/
constexpr std::size_t kPerLine = 6;

constexpr std::string_view kHeader = R"(// Written by colour_displaylight from OpenColorIO's own shader. Do not edit.
//
// displayLight() takes linear Rec. 709 light through the view moya writes an 8-bit picture
// through, ACES 2.0 for a standard screen, to the linear Rec. 709 light the screen gives off.
// The result is neither clamped nor encoded, and alpha is left as it is.
)";

/**
 * The view's transforms as far as its last fixed function, which is the ACES output transform. That
 * gives linear light in the display's primaries. What follows it clamps and encodes the light.
 **/
ocio::ConstProcessorRcPtr processor() {
    const ocio::ConstConfigRcPtr config = ocio::Config::CreateFromFile(std::string(Config::kBuiltIn).c_str());
    const std::string display = config->getDefaultDisplay();
    const ocio::ConstProcessorRcPtr whole =
        config->getProcessor(kSource, display.c_str(), config->getDefaultView(display.c_str()), ocio::TRANSFORM_DIR_FORWARD);
    const ocio::GroupTransformRcPtr steps = whole->getOptimizedProcessor(ocio::OPTIMIZATION_NONE)->createGroupTransform();
    int kept = 0;
    for (int i = 0; i < steps->getNumTransforms(); ++i) {
        if (steps->getTransform(i)->getTransformType() == ocio::TRANSFORM_TYPE_FIXED_FUNCTION) {
            kept = i + 1;
        }
    }
    if (kept == 0) {
        throw std::runtime_error("the default view holds no output transform");
    }
    const ocio::GroupTransformRcPtr light = ocio::GroupTransform::Create();
    for (int i = 0; i < kept; ++i) {
        light->appendTransform(steps->getTransform(i));
    }
    return config->getProcessor(light);
}

/** Replaces every occurrence of one piece of text, and returns how many there were. **/
std::size_t replaceAll(std::string * text, const std::string & from, const std::string & to) {
    std::size_t count = 0;
    for (std::size_t at = text->find(from); at != std::string::npos; at = text->find(from, at + to.size())) {
        text->replace(at, from.size(), to);
        ++count;
    }
    return count;
}

/** The text with no white space at the end of a line, and no empty line at either end. **/
std::string trimmed(const std::string & text) {
    std::string out;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? end : end - start);
        const std::size_t last = line.find_last_not_of(" \t\r");
        out += line.substr(0, last == std::string::npos ? 0 : last + 1) + "\n";
        start = end == std::string::npos ? text.size() : end + 1;
    }
    const std::size_t first = out.find_first_not_of('\n');
    const std::size_t last = out.find_last_not_of('\n');
    return first == std::string::npos ? std::string() : out.substr(first, last - first + 1) + "\n";
}

/**
 * One of the shader's textures as a constant array, and a function that reads the entry whose
 * centre is at a coordinate. OpenColorIO's shader samples its tables only at the centres of their
 * entries, and blends between two for itself.
 **/
std::string arrayOf(const std::string & name, const float * values, std::size_t entries, bool single) {
    const std::string type = single ? "float" : "vec3";
    std::string out = std::format("const {0} {1}_values[{2}] = {0}[{2}](", type, name, entries);
    for (std::size_t i = 0; i < entries; ++i) {
        out += i == 0 ? "" : ",";
        out += i % kPerLine == 0 ? "\n    " : " ";
        if (single) {
            out += std::format("{:#.9g}", values[i]);
        } else {
            out += std::format("vec3({:#.9g}, {:#.9g}, {:#.9g})", values[i * 3], values[(i * 3) + 1], values[(i * 3) + 2]);
        }
    }
    out += std::format(");\nvec4 {0}_at(float at)\n{{\n  return vec4({0}_values[int(at * float({1}))]{2});\n}}\n", name, entries,
        single ? "" : ", 1.0");
    return out;
}

/** Writes each texture the shader declares as an array in its place. **/
void writeTables(const ocio::GpuShaderDescRcPtr & description, std::string * text) {
    for (unsigned int i = 0; i < description->getNumTextures(); ++i) {
        const char * name = nullptr;
        const char * sampler = nullptr;
        unsigned int width = 0;
        unsigned int height = 0;
        ocio::GpuShaderDesc::TextureType channel = ocio::GpuShaderDesc::TEXTURE_RGB_CHANNEL;
        ocio::GpuShaderDesc::TextureDimensions dimensions = ocio::GpuShaderDesc::TEXTURE_1D;
        ocio::Interpolation interpolation = ocio::INTERP_LINEAR;
        description->getTexture(i, name, sampler, width, height, channel, dimensions, interpolation);
        const float * values = nullptr;
        description->getTextureValues(i, values);
        const std::string declared = std::format("uniform sampler1D {};\n", sampler);
        const std::string array = arrayOf(name, values, width, channel == ocio::GpuShaderDesc::TEXTURE_RED_CHANNEL);
        if (dimensions != ocio::GpuShaderDesc::TEXTURE_1D || replaceAll(text, declared, array) != 1) {
            throw std::runtime_error(std::format("the shader's table {} is not one row of values", name));
        }
        replaceAll(text, std::format("texture({},", sampler), std::format("{}_at(", name));
    }
    if (text->find("uniform ") != std::string::npos || text->find("texture(") != std::string::npos) {
        throw std::runtime_error("the shader reads something that is not written as an array");
    }
}

};  // namespace

Transform transform() {
    return Transform(boost::make_shared<const internal::Processor>(processor()->getDefaultCPUProcessor()));
}

std::string shader() {
    // extractGpuShaderInfo() takes the pointer itself, by a reference that is not const
    ocio::GpuShaderDescRcPtr description = ocio::GpuShaderDesc::CreateShaderDesc();
    description->setLanguage(ocio::GPU_LANGUAGE_GLSL_4_0);
    description->setFunctionName("displayLight");
    description->setResourcePrefix("ocio_");
    processor()->getDefaultGPUProcessor()->extractGpuShaderInfo(description);
    std::string text = description->getShaderText();
    writeTables(description, &text);
    return std::string(kHeader) + "\n" + trimmed(text);
}

};  // namespace v3d::colour::tools::displaylight
