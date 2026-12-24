/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/channel/Channel.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device {
class Device;
class Work;
};  // namespace v3d::moya::device

namespace v3d::moya::denoise {

namespace internal {
struct Device;
};  // namespace internal

/**
 * Denoises the pictures of films on one device, through the OIDN device that reads that device's
 * memory. That is OIDN's CPU device for the CPU, its HIP device for an AMD GPU, and its CUDA device
 * for an NVIDIA GPU. OIDN's device is made when the first picture is denoised, and kept for the
 * others.
 *
 * The device's work resolves each picture OIDN reads from the film into the device's own memory,
 * as a snapshot reads it, and OIDN filters it there. Each is filtered by OIDN's RT filter, guided
 * by the albedo and the normal the film's channels hold, of the input scale scaleOf() gives the
 * snapshot's picture. A picture with no albedo is filtered alone. When the
 * device refuses OIDN's device for a GPU, or OIDN cannot make it, the reason is reported and OIDN's
 * CPU device filters host copies of the pictures. A filter that fails is reported, and gives the
 * noisy picture.
 *
 * One thread uses a denoiser at a time, and the device and its work outlive it.
 **/
class Denoiser final {
 public:
    Denoiser(device::Device & device, const boost::shared_ptr<device::Work> & work, const boost::shared_ptr<log::Logger> & logger);

    /**
     * Denoises a film into the denoised copies a snapshot of it holds: the beauty's when denoising
     * it, and each denoised channel's. The guides are filtered first, and every copy is then
     * filtered with cleanAux set.
     *
     * @param snapshot a snapshot of the film, taken with no pass since
     * @param film the film, on the denoiser's device
     * @param channels the channels the film was made from, the guides among them
     **/
    void into(film::Snapshot & snapshot, const film::Film & film, const std::vector<channel::Channel> & channels, bool beauty);

    /**
     * A film's beauty denoised, three floats a pixel, row by row from the top left. A preview is
     * filtered at OIDN's fast quality from the guides as they are. Any other is filtered as into()
     * filters the beauty, and holds the same bytes.
     *
     * @param snapshot a snapshot of the film, taken with no pass since
     **/
    std::vector<float> beauty(const film::Snapshot & snapshot, const film::Film & film, const std::vector<channel::Channel> & channels, bool preview);

 private:
    /** OIDN's device, made on the first call. **/
    internal::Device & made();

    device::Device & device_;
    boost::shared_ptr<device::Work> work_;
    boost::shared_ptr<internal::Device> made_;
    boost::shared_ptr<log::Logger> logger_;
};

};  // namespace v3d::moya::denoise
