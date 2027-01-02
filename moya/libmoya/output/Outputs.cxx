/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/output/Outputs.h>

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/output/Exr.h>
#include <moya/libmoya/output/ExrPart.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Png.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/channel/Cryptomatte.h>
#include <moya/libmoya/output/DeepExr.h>
#include <moya/libmoya/output/ExrMetadata.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::output {

namespace {

Format formatNamed(const std::string & name) {
    if (name == "deepexr") {
        return Format::DeepExr;
    }
    if (name == "png") {
        return Format::Png;
    }
    if (name == "framebuffer") {
        return Format::Framebuffer;
    }
    return Format::Exr;
}

Compression compressionNamed(const std::string & name) {
    const std::map<std::string, Compression> named { { "none", Compression::None }, { "rle", Compression::Rle }, { "zips", Compression::Zips },
        { "zip", Compression::Zip }, { "piz", Compression::Piz }, { "pxr24", Compression::Pxr24 }, { "b44", Compression::B44 },
        { "b44a", Compression::B44a }, { "dwaa", Compression::Dwaa }, { "dwab", Compression::Dwab }, { "htj2k256", Compression::Htj2k256 },
        { "htj2k32", Compression::Htj2k32 } };
    const auto found = named.find(name);
    return found == named.end() ? Compression::Zip : found->second;
}

/** The outputs the scene holds, in its order, before any denoised beauty is added. **/
std::vector<Output> declaredOf(const scene::Scene & scene) {
    std::vector<Output> outputs;
    for (const scene::Handle & made : scene.objects("output")) {
        Output output { .name = scene.name(made),
            .file = scene.value(made, "file").stringArray().front(),
            .format = formatNamed(scene.value(made, "format").stringArray().front()),
            .channels = {},
            .precision = scene.value(made, "precision").stringArray().front() == "float" ? Precision::Float : Precision::Half,
            .compression = compressionNamed(scene.value(made, "compression").stringArray().front()) };
        const std::vector<channel::Channel> every = channel::channelsOf(scene);
        for (const scene::Handle & channel : scene.targets(made, "channels")) {
            const auto named = std::find_if(every.begin(), every.end(), [&](const channel::Channel & held) { return held.film.name == scene.name(channel); });
            const std::optional<channel::Cryptomatte> layer = named == every.end() ? std::nullopt : channel::cryptomatteOf(*named);
            if (!layer) {
                output.channels.push_back(scene.name(channel));
                if (named != every.end() && named->denoised) {
                    output.channels.push_back(channel::denoisedOf(named->film.name));
                }
                continue;
            }
            const std::vector<std::string> ranked = channel::rankChannelsOf(*layer);
            output.channels.insert(output.channels.end(), ranked.begin(), ranked.end());
            output.floats.insert(output.floats.end(), ranked.begin(), ranked.end());
            output.cryptomattes.push_back(layer->name);
        }
        const scene::Value background = scene::option(scene, "background");
        const std::vector<float> & floats = background.floatArray();
        if (floats.size() >= 3U) {
            output.background = glm::vec3 { floats[0], floats[1], floats[2] };
            output.backgroundSpace = background.space();
        }
        outputs.push_back(output);
    }
    return outputs;
}

// an EXR output of a render that denoises its beauty starts with the denoised beauty
std::vector<Output> withDenoised(const scene::Scene & scene, std::vector<Output> outputs) {
    if (!channel::denoisesBeauty(scene)) {
        return outputs;
    }
    for (Output & output : outputs) {
        if (output.format == Format::Exr) {
            output.channels.insert(output.channels.begin(), channel::denoisedOf(std::string(channel::kBeauty)));
        }
    }
    return outputs;
}

/** The offset of a snapshot's denoised beauty, or nothing when it holds none. **/
std::optional<std::uint32_t> denoisedBeautyOf(const film::Snapshot & snapshot) {
    const std::string denoised = channel::denoisedOf(std::string(channel::kBeauty));
    const bool held = std::any_of(snapshot.channels.begin(), snapshot.channels.end(), [&denoised](const film::Channel & channel) { return channel.name == denoised; });
    return held ? std::optional<std::uint32_t>(snapshot.offset(denoised)) : std::nullopt;
}

};  // namespace

film::Snapshot composited(const film::Snapshot & snapshot, const glm::vec3 & background) {
    film::Snapshot out = snapshot;
    const std::optional<std::uint32_t> cleaned = denoisedBeautyOf(out);
    const std::size_t pixels = static_cast<std::size_t>(out.resolution.x) * out.resolution.y;
    for (std::size_t pixel = 0; pixel < pixels && out.stride >= 4U; ++pixel) {
        const std::size_t first = pixel * out.stride;
        const float uncovered = 1.0F - out.values[first + 3U];
        for (std::size_t i = 0; i < 3U; ++i) {
            const float added = uncovered * background[static_cast<glm::length_t>(i)];
            out.values[first + i] += added;
            if (cleaned) {
                out.values[first + *cleaned + i] += added;
            }
        }
        out.values[first + 3U] = 1.0F;
    }
    return out;
}

std::vector<Output> outputsOf(const scene::Scene & scene) {
    return withDenoised(scene, declaredOf(scene));
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file given, then the fallback
std::vector<Output> outputsWritten(const scene::Scene & scene, const std::string & file, const std::string & fallback) {
    std::vector<Output> outputs = declaredOf(scene);
    if (outputs.empty()) {
        outputs.push_back(Output { .name = "",
            .file = file.empty() ? fallback : file,
            .format = Format::Exr,
            .channels = {},
            .precision = Precision::Float,
            .compression = Compression::Zip });
    } else if (!file.empty()) {
        outputs.front().file = file;
    }
    if (!file.empty()) {
        outputs.front().format = formatOfFile(file);
    }
    return withDenoised(scene, outputs);
}

Format formatOfFile(const std::string & file) {
    const std::string png = ".png";
    if (file.size() < png.size()) {
        return Format::Exr;
    }
    std::string ending = file.substr(file.size() - png.size());
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return ending == png ? Format::Png : Format::Exr;
}

std::expected<void, v3d::type::Failure> write(const Output & output, const film::Snapshot & snapshot, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger) {
    film::Snapshot written = snapshot;
    if (output.background) {
        const std::expected<v3d::colour::Transform, v3d::type::Failure> input = config.input(output.backgroundSpace);
        if (!input && logger) {
            logger->get()->warn("using the working space for the background of {}: {}", output.file, input.error().reason);
        }
        written = composited(snapshot, (input ? *input : config.working()).apply(*output.background));
    }
    switch (output.format) {
    case Format::Exr: {
        ExrPart part { .name = "", .outputs = { std::string(channel::kBeauty) }, .precision = output.precision, .compression = output.compression, .floats = output.floats };
        part.outputs.insert(part.outputs.end(), output.channels.begin(), output.channels.end());
        ExrMetadata metadata;
        for (const std::string & layer : output.cryptomattes) {
            const std::string prefix = "cryptomatte/" + channel::keyOf(layer) + "/";
            const auto manifest = written.manifests.find(layer);
            metadata.strings.emplace_back(prefix + "name", layer);
            metadata.strings.emplace_back(prefix + "hash", "MurmurHash3_32");
            metadata.strings.emplace_back(prefix + "conversion", "uint32_to_float32");
            metadata.strings.emplace_back(prefix + "manifest", manifest == written.manifests.end() ? std::string("{}") : manifest->second);
        }
        return writeExr(output.file, written, { part }, metadata);
    }
    case Format::DeepExr:
        return writeDeepExr(output.file, written, output.precision, output.compression);
    case Format::Png: {
        const std::string display = config.defaultDisplay();
        const std::expected<v3d::colour::Transform, v3d::type::Failure> shown = config.display(display, config.defaultView(display));
        if (!shown) {
            return std::unexpected(shown.error());
        }
        // a PNG has room for one picture, and the denoised one is what the render was asked for
        return writePng(output.file, written, denoisedBeautyOf(written).value_or(0U), *shown);
    }
    case Format::Framebuffer:
        logger->get()->info("skipping output {}: framebuffer display is not supported", output.file);
        return {};
    }
    return {};
}

};  // namespace v3d::moya::output
