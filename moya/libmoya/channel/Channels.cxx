/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/channel/Channels.h>

#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Cryptomatte.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/kernel/film/Combine.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::channel {

namespace {

const std::string & stringOf(const scene::Scene & scene, const scene::Handle & object, const std::string & parameter) {
    return scene.value(object, parameter).stringArray().front();
}

Source sourceNamed(const std::string & name) {
    if (name == "primvar") {
        return Source::Primvar;
    }
    if (name == "lpe") {
        return Source::Lpe;
    }
    return Source::Raw;
}

/** A channel's combine, by its filter, or by its source when the filter is the default. **/
kernel::film::Combine combineOf(const std::string & filter, Source source, const std::string & sourceName) {
    const std::map<std::string, kernel::film::Combine> named { { "mean", kernel::film::Combine::Mean }, { "sum", kernel::film::Combine::Sum },
        { "closest", kernel::film::Combine::Closest }, { "min", kernel::film::Combine::Least }, { "max", kernel::film::Combine::Most } };
    const auto found = named.find(filter);
    if (found != named.end()) {
        return found->second;
    }
    const Raw * raw = source == Source::Raw ? rawNamed(sourceName) : nullptr;
    return raw != nullptr ? raw->combine : kernel::film::Combine::Mean;
}

};  // namespace

std::vector<Channel> channelsOf(const scene::Scene & scene) {
    std::vector<Channel> channels;
    std::vector<scene::Handle> seen;
    for (const scene::Handle & output : scene.objects("output")) {
        for (const scene::Handle & channel : scene.targets(output, "channels")) {
            const auto same = [&channel](const scene::Handle & held) {
                return held == channel;
            };
            if (std::any_of(seen.begin(), seen.end(), same)) {
                continue;
            }
            seen.push_back(channel);
            const Source source = sourceNamed(stringOf(scene, channel, "sourceType"));
            const std::string sourceName = stringOf(scene, channel, "sourceName");
            channels.push_back(Channel { .film = { .name = scene.name(channel),
                                             .components = static_cast<std::uint32_t>(scene.value(channel, "components").integerArray().front()),
                                             .combine = combineOf(stringOf(scene, channel, "filter"), source, sourceName) },
                .source = source,
                .sourceName = sourceName,
                .ranks = static_cast<std::uint32_t>(std::max(scene.value(channel, "ranks").integerArray().front(), 1)),
                .denoised = scene.value(channel, "denoise").integerArray().front() != 0 });
        }
    }
    const bool denoising = denoisesBeauty(scene) || std::any_of(channels.begin(), channels.end(), [](const Channel & each) { return each.denoised; });
    for (const Raw & raw : kRaws) {
        if (raw.guide.empty()) {
            continue;
        }
        const bool held = std::any_of(channels.begin(), channels.end(), [&](const Channel & each) {
            return each.source == Source::Raw && each.sourceName == raw.name && each.film.components == raw.components;
        });
        if (denoising && !held) {
            channels.push_back(Channel { .film = { .name = std::string(raw.guide), .components = raw.components, .combine = raw.combine },
                .source = Source::Raw,
                .sourceName = std::string(raw.name) });
        }
    }
    return channels;
}

std::optional<std::uint32_t> guideOf(const film::Snapshot & snapshot, const std::vector<Channel> & channels, const std::string & reading) {
    for (const Channel & channel : channels) {
        if (channel.source == Source::Raw && channel.sourceName == reading && channel.film.components == 3U) {
            return snapshot.offset(channel.film.name);
        }
    }
    return std::nullopt;
}

bool denoisesBeauty(const scene::Scene & scene) {
    return scene::option(scene, "denoise").integerArray().front() != 0;
}

std::string denoisedOf(const std::string & channel) {
    return channel + std::string(kDenoised);
}

std::vector<film::Channel> filmChannelsOf(const scene::Scene & scene) {
    std::vector<film::Channel> film;
    for (const Channel & channel : channelsOf(scene)) {
        const std::optional<Cryptomatte> layer = cryptomatteOf(channel);
        if (!layer) {
            film.push_back(channel.film);
            if (channel.denoised) {
                film.push_back(film::Channel { .name = denoisedOf(channel.film.name), .components = 3U, .combine = kernel::film::Combine::Sum });
            }
            continue;
        }
        for (const std::string & ranked : rankChannelsOf(*layer)) {
            film.push_back(film::Channel { .name = ranked, .components = 2U * kRanksPerChannel, .combine = kernel::film::Combine::Sum });
        }
    }
    if (denoisesBeauty(scene)) {
        film.push_back(film::Channel { .name = denoisedOf(std::string(kBeauty)), .components = 3U, .combine = kernel::film::Combine::Sum });
    }
    return film;
}

};  // namespace v3d::moya::channel
