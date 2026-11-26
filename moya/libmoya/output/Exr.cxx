/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/output/Exr.h>

#include <api/type/Failure.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/output/Chromaticities.h>
#include <moya/libmoya/output/ExrMetadata.h>
#include <moya/libmoya/output/ExrPart.h>
#include <moya/libmoya/internal/ExrBase.h>
#include <moya/libmoya/output/internal/ExrWindows.h>
#include <Imath/ImathBox.h>
#include <Imath/ImathMatrix.h>
#include <Imath/half.h>
#include <Imath/ImathVec.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfCompression.h>
#include <OpenEXR/ImfFloatAttribute.h>
#include <OpenEXR/ImfStringAttribute.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfMultiPartOutputFile.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfOutputPart.h>
#include <OpenEXR/ImfPartType.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStandardAttributes.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::output {

namespace {

/** A part's channels: each one's name in the file, and where its float sits in a pixel. **/
typedef std::vector<std::pair<std::string, std::uint32_t>> FileChannels;

/** Where a part's channel of the count of samples sits, in place of a float of a pixel. **/
constexpr std::uint32_t kCounted = std::numeric_limits<std::uint32_t>::max();

/** The suffixes of a channel of several floats, in order. **/
constexpr const char * const kComponents[4] = { "R", "G", "B", "A" };

/**
 * Where a snapshot holds the channel of a name.
 *
 * @throws std::invalid_argument when it holds none of that name
 **/
std::size_t indexOf(const film::Snapshot & snapshot, const std::string & output) {
    for (std::size_t index = 0; index < snapshot.channels.size(); ++index) {
        if (snapshot.channels[index].name == output) {
            return index;
        }
    }
    throw std::invalid_argument("an EXR part names " + output + ", which is not one of the film's outputs");
}

/**
 * Whether a channel in the file is written as 32-bit floats whatever the part's precision: one of
 * a film channel the part names among its floats, by the film channel's name before its dot.
 **/
bool floated(const ExrPart & part, const std::string & name) {
    const std::string channel = name.substr(0, name.rfind('.'));
    return std::find(part.floats.begin(), part.floats.end(), channel) != part.floats.end();
}

/**
 * The channels a part holds, in the order its outputs name them. OpenEXR keeps one channel of a
 * name, so an output named twice, or two outputs that give the same name in the file, are refused
 * with the name.
 **/
std::expected<FileChannels, v3d::type::Failure> channelsOf(const film::Snapshot & snapshot, const ExrPart & part) {
    if (part.outputs.empty()) {
        throw std::invalid_argument("an EXR part with no outputs");
    }
    FileChannels out;
    std::set<std::string> named;
    std::set<std::string> inFile;
    std::optional<std::string> clash;
    const auto add = [&out, &inFile, &clash](const std::string & name, std::uint32_t offset) {
        if (!inFile.insert(name).second && !clash) {
            clash = name;
        }
        out.emplace_back(name, offset);
    };
    for (const std::string & output : part.outputs) {
        if (!named.insert(output).second) {
            return v3d::type::fail("an EXR part holds " + output + " twice");
        }
        if (output == kBeauty) {
            if (snapshot.stride < kernel::film::kBeautyFloats) {
                throw std::invalid_argument("an EXR part names the beauty, which a snapshot of fewer floats than its four does not hold");
            }
            for (std::uint32_t i = 0; i < kernel::film::kBeautyFloats; ++i) {
                add(kComponents[i], i);
            }
            continue;
        }
        if (output == kSampleCount) {
            if (snapshot.samples.size() != static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y) {
                throw std::invalid_argument("an EXR part names the count of samples, which the snapshot does not hold");
            }
            add(std::string(kSampleCount), kCounted);
            continue;
        }
        const std::size_t index = indexOf(snapshot, output);
        const film::Channel & channel = snapshot.channels[index];
        const std::uint32_t first = snapshot.offsets.at(index);
        if (channel.components == 1) {
            add(channel.name, first);
            continue;
        }
        for (std::uint32_t i = 0; i < channel.components; ++i) {
            add(channel.name + "." + kComponents[i], first + i);
        }
    }
    if (clash) {
        return v3d::type::fail("an EXR part would hold two channels named " + *clash);
    }
    return out;
}

Imf::Compression compressionOf(Compression compression) {
    switch (compression) {
    case Compression::None:
        return Imf::NO_COMPRESSION;
    case Compression::Rle:
        return Imf::RLE_COMPRESSION;
    case Compression::Zips:
        return Imf::ZIPS_COMPRESSION;
    case Compression::Zip:
        return Imf::ZIP_COMPRESSION;
    case Compression::Piz:
        return Imf::PIZ_COMPRESSION;
    case Compression::Pxr24:
        return Imf::PXR24_COMPRESSION;
    case Compression::B44:
        return Imf::B44_COMPRESSION;
    case Compression::B44a:
        return Imf::B44A_COMPRESSION;
    case Compression::Dwaa:
        return Imf::DWAA_COMPRESSION;
    case Compression::Dwab:
        return Imf::DWAB_COMPRESSION;
    case Compression::Htj2k256:
        return Imf::HTJ2K256_COMPRESSION;
    case Compression::Htj2k32:
        return Imf::HTJ2K32_COMPRESSION;
    }
    return Imf::ZIP_COMPRESSION;
}

/**
 * A glm matrix as Imath's. glm multiplies column vectors and Imath row vectors, so Imath's matrix
 * is the transpose, which holds the same floats at the same indices.
 **/
Imath::M44f matrixOf(const glm::mat4 & matrix) {
    Imath::M44f out;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            out[i][j] = matrix[i][j];
        }
    }
    return out;
}

/** The header of one part. **/
Imf::Header headerOf(const film::Snapshot & snapshot, const ExrPart & part, const FileChannels & channels, const ExrMetadata & metadata) {
    const internal::Windows windows = internal::windowsOf(snapshot);
    Imf::Header header(windows.display, windows.data);
    header.compression() = compressionOf(part.compression);
    for (const auto & [name, offset] : channels) {
        header.channels().insert(name, Imf::Channel(part.precision == Precision::Float || floated(part, name) ? Imf::FLOAT : Imf::HALF));
    }
    if (!part.name.empty()) {
        header.setName(part.name);
    }
    header.setType(Imf::SCANLINEIMAGE);

    if (!metadata.colourSpace.empty()) {
        Imf::addColorInteropID(header, metadata.colourSpace);
    }
    for (std::size_t i = 0; i < kLinearSpaces; ++i) {
        if (metadata.colourSpace == kLinearIds[i]) {
            const auto & xy = kLinearPrimaries[i];
            Imf::addChromaticities(header, Imf::Chromaticities(Imath::V2f(xy[0][0], xy[0][1]), Imath::V2f(xy[1][0], xy[1][1]),
                Imath::V2f(xy[2][0], xy[2][1]), Imath::V2f(xy[3][0], xy[3][1])));
        }
    }
    if (metadata.worldToCamera) {
        Imf::addWorldToCamera(header, matrixOf(*metadata.worldToCamera));
    }
    if (metadata.worldToScreen) {
        Imf::addWorldToNDC(header, matrixOf(*metadata.worldToScreen));
    }
    if (metadata.renderSeconds) {
        header.insert("moya/renderTime", Imf::FloatAttribute(*metadata.renderSeconds));
    }
    for (const auto & [name, value] : metadata.strings) {
        header.insert(name, Imf::StringAttribute(value));
    }
    return header;
}

/**
 * Where OpenEXR reads each of a part's channels from. A float part reads the snapshot's floats in
 * place. A half part reads halves, converted into the storage given first, because OpenEXR
 * converts between pixel types only when it reads a file.
 **/
Imf::FrameBuffer frameOf(const film::Snapshot & snapshot, const FileChannels & channels, const ExrPart & part,
    const std::vector<float> & counts, std::vector<half> & halves) {
    Imf::FrameBuffer out;
    const Imath::Box2i data = internal::windowsOf(snapshot).data;
    if (part.precision == Precision::Float) {
        // OpenEXR reads through a pointer that is not const, and writing a file reads nothing back
        char * const base = const_cast<char *>(reinterpret_cast<const char *>(snapshot.values.data()));
        const std::size_t across = sizeof(float) * snapshot.stride;
        const std::size_t down = across * snapshot.resolution.x;
        for (const auto & [name, offset] : channels) {
            if (offset == kCounted) {
                char * const counted = const_cast<char *>(reinterpret_cast<const char *>(counts.data()));
                out.insert(name, Imf::Slice(Imf::FLOAT, moya::internal::based(counted, data, sizeof(float), sizeof(float) * snapshot.resolution.x), sizeof(float),
                    sizeof(float) * snapshot.resolution.x));
                continue;
            }
            out.insert(name, Imf::Slice(Imf::FLOAT, moya::internal::based(base + (offset * sizeof(float)), data, across, down), across, down));
        }
        return out;
    }

    const std::size_t pixels = static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y;
    const std::size_t count = channels.size();
    halves.resize(pixels * count);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint32_t offset = channels[i].second;
            halves[(pixel * count) + i] = half(offset == kCounted ? counts[pixel] : snapshot.values[(pixel * snapshot.stride) + offset]);
        }
    }
    char * const base = reinterpret_cast<char *>(halves.data());
    const std::size_t across = sizeof(half) * count;
    const std::size_t down = across * snapshot.resolution.x;
    // OpenEXR reads through a pointer that is not const, and writing a file reads nothing back
    char * const floats = const_cast<char *>(reinterpret_cast<const char *>(snapshot.values.data()));
    const std::size_t floatAcross = sizeof(float) * snapshot.stride;
    const std::size_t floatDown = floatAcross * snapshot.resolution.x;
    for (std::size_t i = 0; i < count; ++i) {
        if (floated(part, channels[i].first)) {
            out.insert(channels[i].first,
                Imf::Slice(Imf::FLOAT, moya::internal::based(floats + (channels[i].second * sizeof(float)), data, floatAcross, floatDown), floatAcross, floatDown));
            continue;
        }
        out.insert(channels[i].first, Imf::Slice(Imf::HALF, moya::internal::based(base + (i * sizeof(half)), data, across, down), across, down));
    }
    return out;
}

};  // namespace

std::expected<void, v3d::type::Failure> writeExr(const std::string & path, const film::Snapshot & snapshot, const std::vector<ExrPart> & parts,
    const ExrMetadata & metadata) {
    if (parts.empty()) {
        throw std::invalid_argument("an EXR file with no parts");
    }
    if (snapshot.values.size() != static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y * snapshot.stride) {
        throw std::invalid_argument("a snapshot whose values do not fill its resolution");
    }
    if (parts.size() > 1) {
        std::set<std::string> names;
        for (const ExrPart & part : parts) {
            if (part.name.empty() || !names.insert(part.name).second) {
                throw std::invalid_argument("each part of a multi-part EXR file needs a name of its own");
            }
        }
    }

    std::vector<FileChannels> channels;
    std::vector<Imf::Header> headers;
    for (const ExrPart & part : parts) {
        std::expected<FileChannels, v3d::type::Failure> held = channelsOf(snapshot, part);
        if (!held) {
            return std::unexpected(held.error());
        }
        channels.push_back(std::move(*held));
        headers.push_back(headerOf(snapshot, part, channels.back(), metadata));
    }

    // OpenEXR writes floats or halves, so each count of samples is written as a float
    std::vector<float> counts;
    counts.reserve(snapshot.samples.size());
    for (const std::uint32_t samples : snapshot.samples) {
        counts.push_back(static_cast<float>(samples));
    }
    const int rows = static_cast<int>(snapshot.resolution.y);
    std::vector<std::vector<half>> halves(parts.size());
    try {
        if (parts.size() == 1) {
            Imf::OutputFile file(path.c_str(), headers.front());
            file.setFrameBuffer(frameOf(snapshot, channels.front(), parts.front(), counts, halves.front()));
            file.writePixels(rows);
            return {};
        }
        Imf::MultiPartOutputFile file(path.c_str(), headers.data(), static_cast<int>(headers.size()));
        for (std::size_t i = 0; i < parts.size(); ++i) {
            Imf::OutputPart part(file, static_cast<int>(i));
            part.setFrameBuffer(frameOf(snapshot, channels[i], parts[i], counts, halves[i]));
            part.writePixels(rows);
        }
    } catch (const std::exception & error) {
        return v3d::type::fail("cannot write " + path + ": " + error.what());
    }
    return {};
}

};  // namespace v3d::moya::output
