/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/denoise/Denoiser.h>

#include <api/log/Logger.h>
#include <moya/libmoya/denoise/Denoise.h>
#include <moya/libmoya/denoise/internal/Device.h>
#include <moya/libmoya/denoise/internal/Filtering.h>
#include <moya/libmoya/denoise/internal/Guides.h>
#include <moya/libmoya/denoise/internal/Picture.h>
#include <moya/libmoya/denoise/internal/Pictures.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/kernel/film/Combine.h>
#include <moya/libmoya/kernel/film/Resolve.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

#include <OpenImageDenoise/oidn.hpp>

namespace v3d::moya::denoise {

namespace {

using internal::Filtering;
using internal::Guides;
using internal::Picture;
using internal::Pictures;

/** The floats of a colour. **/
constexpr std::size_t kComponents = kernel::film::kResolvedFloats;

/** A snapshot's three floats from an offset of each pixel, packed. **/
std::vector<float> pictureAt(const film::Snapshot & snapshot, std::uint32_t offset) {
    const std::size_t pixels = static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y;
    std::vector<float> out(pixels * kComponents);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t i = 0; i < kComponents; ++i) {
            out[(pixel * kComponents) + i] = snapshot.values[(pixel * snapshot.stride) + offset + i];
        }
    }
    return out;
}

/** A packed picture written to an offset of each pixel. **/
void putAt(film::Snapshot & snapshot, std::uint32_t offset, const std::vector<float> & picture) {
    const std::size_t pixels = static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t i = 0; i < kComponents; ++i) {
            snapshot.values[(pixel * snapshot.stride) + offset + i] = picture[(pixel * kComponents) + i];
        }
    }
}

/** Whether a snapshot's floats at an offset are weighted means, as the beauty's are. **/
bool meanAt(const film::Snapshot & snapshot, std::uint32_t offset) {
    for (std::size_t i = 0; i < snapshot.channels.size(); ++i) {
        if (snapshot.offsets[i] == offset) {
            return snapshot.channels[i].combine == kernel::film::Combine::Mean;
        }
    }
    return true;
}

/** Whether the device has failed, which is then reported. **/
bool failed(oidn::DeviceRef & device, const std::string & what, const boost::shared_ptr<log::Logger> & logger) {
    const char * message = nullptr;
    if (device.getError(message) == oidn::Error::None) {
        return false;
    }
    if (logger) {
        logger->get()->error("OIDN could not denoise {}: {}, so it is written noisy", what, message == nullptr ? "no reason given" : message);
    }
    return true;
}

/** A guide filtered by the RT filter alone, in place, as OIDN's guides are cleaned. **/
void cleaned(oidn::DeviceRef & device, const char * name, Picture & guide, const glm::uvec2 & resolution) {
    oidn::FilterRef filter = device.newFilter("RT");
    filter.setImage(name, guide.data(), oidn::Format::Float3, resolution.x, resolution.y);
    filter.setImage("output", guide.data(), oidn::Format::Float3, resolution.x, resolution.y);
    filter.commit();
    filter.execute();
}

/** The guides of a film, cleaned when asked. **/
Guides guidesOf(oidn::DeviceRef & device, Pictures & pictures, const film::Snapshot & snapshot, const std::vector<channel::Channel> & channels, bool clean,
    const boost::shared_ptr<log::Logger> & logger) {
    Guides out;
    const std::optional<std::uint32_t> albedoAt = channel::guideOf(snapshot, channels, "albedo");
    const std::optional<std::uint32_t> normalAt = channel::guideOf(snapshot, channels, "denoisingNormal");
    if (albedoAt) {
        out.albedo = pictures.resolved(*albedoAt, meanAt(snapshot, *albedoAt));
    }
    if (normalAt) {
        out.normal = pictures.resolved(*normalAt, meanAt(snapshot, *normalAt));
    }
    if (clean) {
        if (out.albedo) {
            cleaned(device, "albedo", *out.albedo, snapshot.resolution);
        }
        if (out.normal) {
            cleaned(device, "normal", *out.normal, snapshot.resolution);
        }
        out.usable = !failed(device, "its guides", logger);
        out.clean = true;
    }
    return out;
}

/** One picture denoised, or the noisy one when the filter fails. **/
std::vector<float> filtered(oidn::DeviceRef & device, Pictures & pictures, Guides & guides, const film::Snapshot & snapshot, const Filtering & filtering,
    const boost::shared_ptr<log::Logger> & logger) {
    const glm::uvec2 & resolution = snapshot.resolution;
    Picture noisy = pictures.resolved(filtering.offset, meanAt(snapshot, filtering.offset));
    Picture output = pictures.blank();
    oidn::FilterRef filter = device.newFilter("RT");
    filter.setImage("color", noisy.data(), oidn::Format::Float3, resolution.x, resolution.y);
    if (guides.usable && guides.albedo) {
        filter.setImage("albedo", guides.albedo->data(), oidn::Format::Float3, resolution.x, resolution.y);
        if (guides.normal) {
            filter.setImage("normal", guides.normal->data(), oidn::Format::Float3, resolution.x, resolution.y);
        }
        filter.set("cleanAux", guides.clean);
    }
    filter.setImage("output", output.data(), oidn::Format::Float3, resolution.x, resolution.y);
    filter.set("hdr", true);
    filter.set("inputScale", scaleOf(snapshot.values, snapshot.stride, filtering.offset, static_cast<std::size_t>(resolution.x) * resolution.y));
    if (filtering.fast) {
        filter.set("quality", oidn::Quality::Fast);
    }
    filter.commit();
    filter.execute();
    return failed(device, filtering.what, logger) ? pictureAt(snapshot, filtering.offset) : pictures.taken(output);
}

};  // namespace

Denoiser::Denoiser(device::Device & device, const boost::shared_ptr<device::Work> & work, const boost::shared_ptr<log::Logger> & logger) :
    device_(device), work_(work), made_(boost::make_shared<internal::Device>()), logger_(logger) {
}

internal::Device & Denoiser::made() {
    if (made_->device) {
        return *made_;
    }
    const device::Device::Denoising denoising = device_.denoising();
    if (denoising.kind != device::Device::Denoising::Kind::Cpu) {
        std::string refused = denoising.refused;
        if (refused.empty()) {
            made_->device = denoising.kind == device::Device::Denoising::Kind::Hip ? oidn::newHIPDevice(denoising.ordinal, nullptr)
                                                                                   : oidn::newCUDADevice(denoising.ordinal, nullptr);
            made_->device.commit();
            const char * message = nullptr;
            if (made_->device.getError(message) == oidn::Error::None) {
                return *made_;
            }
            refused = message == nullptr ? "no reason given" : message;
        }
        if (logger_) {
            logger_->get()->warn("OIDN cannot denoise on {}: {}, so it denoises copies of its pictures on the CPU", device_.name(), refused);
        }
        made_->copied = true;
    }
    made_->device = oidn::newDevice(oidn::DeviceType::CPU);
    made_->device.commit();
    return *made_;
}

void Denoiser::into(film::Snapshot & snapshot, const film::Film & film, const std::vector<channel::Channel> & channels, bool beauty) {
    struct Target {
        std::string name;
        std::uint32_t from { 0 };
        std::uint32_t to { 0 };
    };
    std::vector<Target> targets;
    if (beauty) {
        targets.push_back(Target { .name = "the beauty", .from = 0, .to = snapshot.offset(channel::denoisedOf(std::string(channel::kBeauty))) });
    }
    for (const channel::Channel & channel : channels) {
        if (channel.denoised) {
            targets.push_back(Target { .name = channel.film.name, .from = snapshot.offset(channel.film.name), .to = snapshot.offset(channel::denoisedOf(channel.film.name)) });
        }
    }
    if (targets.empty()) {
        return;
    }
    internal::Device & oidn = made();
    Pictures pictures(device_, *work_, film, oidn.copied);
    Guides guides = guidesOf(oidn.device, pictures, snapshot, channels, true, logger_);
    for (const Target & target : targets) {
        putAt(snapshot, target.to, filtered(oidn.device, pictures, guides, snapshot, Filtering { .offset = target.from, .fast = false, .what = target.name }, logger_));
    }
}

std::vector<float> Denoiser::beauty(const film::Snapshot & snapshot, const film::Film & film, const std::vector<channel::Channel> & channels, bool preview) {
    internal::Device & oidn = made();
    Pictures pictures(device_, *work_, film, oidn.copied);
    Guides guides = guidesOf(oidn.device, pictures, snapshot, channels, !preview, logger_);
    return filtered(oidn.device, pictures, guides, snapshot, Filtering { .offset = 0, .fast = preview, .what = "the beauty" }, logger_);
}

};  // namespace v3d::moya::denoise
