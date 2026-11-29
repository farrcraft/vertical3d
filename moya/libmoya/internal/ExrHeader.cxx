/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/internal/ExrHeader.h>

#include <moya/libmoya/output/Chromaticities.h>
#include <Imath/ImathVec.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfStandardAttributes.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::internal {

std::string componentOf(const std::string & channel, std::uint32_t component) {
    return channel + "." + kRgba.at(component);
}

std::optional<std::vector<std::string>> pictureChannelsOf(const Imf::Header & header) {
    const Imf::ChannelList & list = header.channels();
    std::vector<std::string> out;
    if (list.findChannel(kRgba[0]) != nullptr || list.findChannel(kRgba[1]) != nullptr || list.findChannel(kRgba[2]) != nullptr) {
        out = { kRgba[0], kRgba[1], kRgba[2] };
    } else if (list.findChannel(kGrey) != nullptr) {
        out = { kGrey };
    } else {
        return std::nullopt;
    }
    if (list.findChannel(kRgba[3]) != nullptr) {
        out.emplace_back(kRgba[3]);
    }
    return out;
}

std::string interopOf(const Imf::Header & header) {
    if (!Imf::hasChromaticities(header)) {
        return output::kLinearIds[output::kRec709];
    }
    const Imf::Chromaticities & given = Imf::chromaticities(header);
    const float xy[4][2] = {
        { given.red.x, given.red.y }, { given.green.x, given.green.y }, { given.blue.x, given.blue.y }, { given.white.x, given.white.y },
    };
    return output::linearIdOf(xy);
}

void addPrimaries(Imf::Header & header, std::size_t space) {
    const auto & xy = output::kLinearPrimaries[space];
    Imf::addChromaticities(header, Imf::Chromaticities(Imath::V2f(xy[0][0], xy[0][1]), Imath::V2f(xy[1][0], xy[1][1]), Imath::V2f(xy[2][0], xy[2][1]),
        Imath::V2f(xy[3][0], xy[3][1])));
}

};  // namespace v3d::moya::internal
