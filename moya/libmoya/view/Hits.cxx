/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/view/Hits.h>

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/view/HitChannels.h>
#include <moya/libmoya/output/Exr.h>
#include <moya/libmoya/output/ExrPart.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/view/Tracing.h>

#include <cstdint>
#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::view {

std::expected<film::Snapshot, v3d::type::Failure> hits(device::Device & device, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, float time,
    Tracer tracer) {
    const kernel::camera::Camera camera = camera::fromScene(scene);
    // the brute-force traversal places the scene at the time every ray is drawn at
    const Tracing tracing(device, geometry::gather(scene, logger), tracer, camera.open + (time * (camera.close - camera.open)));
    const glm::uvec2 resolution { static_cast<std::uint32_t>(camera.resolution.x), static_cast<std::uint32_t>(camera.resolution.y) };
    film::Film picture(device, resolution,
        { { .name = kDepth, .components = 1 }, { .name = kNormal, .components = 3 }, { .name = kInstance, .components = 1 },
            { .name = kFace, .components = 1 }, { .name = kCoverage, .components = 1 } });
    const kernel::view::HitChannels channels { .depth = picture.offset(kDepth), .normal = picture.offset(kNormal),
        .instance = picture.offset(kInstance), .face = picture.offset(kFace), .coverage = picture.offset(kCoverage) };
    const boost::shared_ptr<device::Work> work = device.work();
    if (tracer == Tracer::Hierarchy) {
        if (std::expected<void, v3d::type::Failure> ready = work->ready(); !ready) {
            return std::unexpected(ready.error());
        }
    }
    picture.pass([&](const kernel::film::Pixels & pixels) {
        const device::Work::HitInputs inputs { .pixels = pixels, .channels = channels, .camera = camera, .surfaces = tracing.world().view(), .time = time };
        work->hits(resolution, inputs, tracing.traversal());
    });
    return picture.snapshot();
}

std::expected<void, v3d::type::Failure> writeHits(const std::string & path, const film::Snapshot & snapshot) {
    return output::writeExr(path, snapshot,
        { { .name = "", .outputs = { std::string(channel::kBeauty), kDepth, kNormal, kInstance, kFace, kCoverage },
            .precision = output::Precision::Float } },
        {});
}

};  // namespace v3d::moya::view
