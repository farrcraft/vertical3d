/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/DeviceGroups.h>

#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Motion.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/osl/File.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/osl/Space.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Textures.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

DeviceGroups::DeviceGroups(device::Device & device, const Library & library, const Callables & callables, const scene::Scene & scene,
    const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const texture::Textures * textures,
    const std::vector<texture::Request> & images)
    : device_(device), library_(library) {
    placed_.groups = held(callables.groups());
    placed_.integerInputs = held(callables.integerInputs());
    placed_.outputs = held(callables.outputs());

    kernel::osl::Scene & out = placed_.scene;
    out.camera = camera::fromScene(scene);
    out.pixelAspect = scene::option(scene, "pixelAspect").floatArray().front();
    std::vector<kernel::osl::Space> spaces;
    std::vector<kernel::geometry::Key> keys;
    for (const scene::Handle & handle : scene.objects("coordinateSystem")) {
        const scene::Samples & samples = scene.samples(handle, "transform");
        kernel::osl::Space space;
        space.name = library_.hash(scene.name(handle));
        if (samples.times.size() > 1U) {
            const std::vector<kernel::geometry::Key> moving = geometry::keys(samples);
            space.keys = static_cast<std::uint32_t>(keys.size());
            space.keyCount = static_cast<std::uint32_t>(moving.size());
            keys.insert(keys.end(), moving.begin(), moving.end());
        } else {
            space.still = samples.values.front().matrixAt(0);
        }
        spaces.push_back(space);
    }
    out.spaces = held(spaces);
    out.keys = held(keys);
    std::vector<std::uint64_t> instances;
    for (const scene::Handle & handle : scene.objects("instance")) {
        if (handle.index >= instances.size()) {
            instances.resize(static_cast<std::size_t>(handle.index) + 1U, 0U);
        }
        instances[handle.index] = library_.hash(scene.name(handle));
    }
    out.instances = held(instances);
    std::vector<std::uint64_t> primvars;
    primvars.reserve(primvarNames.size());
    for (const std::string & name : primvarNames) {
        primvars.push_back(library_.hash(name));
    }
    out.primvars = held(primvars);
    if (textures != nullptr) {
        // the first image of a file read as a shader reads it is the file's texture
        std::vector<kernel::osl::File> files;
        std::set<std::string, std::less<>> seen;
        for (std::size_t i = 0; i < images.size(); ++i) {
            if (images[i] == imageOf(images[i].file) && seen.insert(images[i].file).second) {
                files.push_back(kernel::osl::File { .name = library_.hash(images[i].file), .image = static_cast<std::uint32_t>(i) });
            }
        }
        out.files = held(files);
        std::vector<std::uint32_t> channels(textures->cache().textures().size());
        for (std::size_t i = 0; i < channels.size(); ++i) {
            channels[i] = textures->cache().channels(static_cast<std::uint32_t>(i));
        }
        out.channels = held(channels);
    }
    surfaces_ = device::uploaded(device_, std::vector<kernel::surface::Surfaces> { surfaces });
    out.surfaces = static_cast<const kernel::surface::Surfaces *>(surfaces_->address());
    place();
}

void DeviceGroups::label(const std::vector<std::string> & labels) {
    std::vector<std::uint64_t> hashes;
    hashes.reserve(labels.size());
    for (const std::string & name : labels) {
        hashes.push_back(library_.hash(name));
    }
    labels_.reset();
    placed_.scene.labels = {};
    if (!hashes.empty()) {
        labels_ = device::uploaded(device_, hashes);
        placed_.scene.labels = kernel::Array<std::uint64_t> { static_cast<std::uint64_t *>(labels_->address()), static_cast<std::uint32_t>(hashes.size()) };
    }
    place();
}

const kernel::osl::Groups * DeviceGroups::groups() const {
    return static_cast<const kernel::osl::Groups *>(groups_->address());
}

template <typename T>
kernel::Array<T> DeviceGroups::held(const std::vector<T> & values) {
    if (values.empty()) {
        return {};
    }
    buffers_.push_back(device::uploaded(device_, values));
    return kernel::Array<T> { static_cast<T *>(buffers_.back()->address()), static_cast<std::uint32_t>(values.size()) };
}

void DeviceGroups::place() {
    if (!groups_) {
        groups_ = device_.allocate(sizeof(kernel::osl::Groups));
    }
    device_.upload(*groups_, &placed_, sizeof(placed_));
}

};  // namespace v3d::moya::osl
