/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/output/ExrImage.h>

#include <api/type/Failure.h>
#include <moya/libmoya/internal/ExrBase.h>
#include <moya/libmoya/internal/ExrHeader.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfEnvmap.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStandardAttributes.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::output {

namespace {

/** An EXR file's image, read as readExr() says. It throws what OpenEXR throws. **/
ExrImage imageOf(const std::string & path) {
    Imf::InputFile file(path.c_str());
    const Imf::Header & header = file.header();
    const Imath::Box2i & window = header.dataWindow();
    ExrImage out;
    out.width = static_cast<std::uint32_t>(window.max.x - window.min.x + 1);
    out.height = static_cast<std::uint32_t>(window.max.y - window.min.y + 1);
    out.interopId = moya::internal::interopOf(header);
    out.cube = Imf::hasEnvmap(header) && Imf::envmap(header) == Imf::ENVMAP_CUBE;
    out.texels.assign(static_cast<std::size_t>(out.width) * out.height, glm::vec3 { 0.0F });
    char * const base = moya::internal::based(reinterpret_cast<char *>(out.texels.data()), window, sizeof(glm::vec3), sizeof(glm::vec3) * out.width);
    const std::optional<std::vector<std::string>> held = moya::internal::pictureChannelsOf(header);
    const bool grey = held && held->front() == moya::internal::kGrey;
    Imf::FrameBuffer buffer;
    // a channel the file lacks is filled with zero, and a grey file's Y is read as red alone
    for (std::size_t component = 0; component < (grey ? 1U : 3U); ++component) {
        buffer.insert(grey ? moya::internal::kGrey : moya::internal::kRgba.at(component),
            Imf::Slice(Imf::FLOAT, base + (component * sizeof(float)), sizeof(glm::vec3), sizeof(glm::vec3) * out.width, 1, 1, 0.0));
    }
    file.setFrameBuffer(buffer);
    file.readPixels(window.min.y, window.max.y);
    if (grey) {
        for (glm::vec3 & texel : out.texels) {
            texel = glm::vec3 { texel.x };
        }
    }
    return out;
}

};  // namespace

std::expected<ExrImage, v3d::type::Failure> readExr(const std::string & path) {
    try {
        return imageOf(path);
    } catch (const std::exception & error) {
        return v3d::type::fail("cannot read " + path + ": " + error.what());
    }
}

};  // namespace v3d::moya::output
