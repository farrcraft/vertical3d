/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::osl {

/**
 * A render's groups of OSL shaders as a GPU runs them: the tables of callables, and the scene the
 * services read, held in a device's memory as kernel::osl::Groups.
 *
 * The scene holds the camera and the pixel aspect the options give, and each coordinate system
 * the scene names. It holds the name of each instance by its index, the name of each primvar by
 * its number, and the render's labels. Each name is held as the hash OSL gives it, and an instance
 * with no name holds 0. The surfaces are those the GPU shades.
 *
 * It holds each file a shader's texture() reads as the CPU's services read it, by its name's hash:
 * the first of the images that reads the file as a colour in its own space. It holds how many
 * channels each texture of the catalog holds.
 **/
class DeviceGroups final {
 public:
    /**
     * @param device the device whose memory holds the groups, which outlives this
     * @param library the library moya_osl, which hashes each name and outlives this
     * @param callables the groups, as made again for the GPU
     * @param scene the scene the camera, the options, the coordinate systems and the instances'
     *        names are read from
     * @param surfaces the surfaces in the device's memory, which outlive this
     * @param primvarNames the name of each primvar the surfaces hold, by its number
     * @param textures the textures a lookup reads, or null for none
     * @param images every image the textures hold, by its number in their catalog
     **/
    DeviceGroups(device::Device & device, const Library & library, const Callables & callables, const scene::Scene & scene,
        const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const texture::Textures * textures = nullptr,
        const std::vector<texture::Request> & images = {});

    ~DeviceGroups() = default;
    DeviceGroups(const DeviceGroups &) = delete;
    DeviceGroups & operator=(const DeviceGroups &) = delete;
    DeviceGroups(DeviceGroups &&) = delete;
    DeviceGroups & operator=(DeviceGroups &&) = delete;

    /**
     * Gives the render's labels, which a closure's label is numbered among, in place of those
     * given before. No group runs while they change.
     **/
    void label(const std::vector<std::string> & labels);

    /** The groups in the device's memory, which the host cannot read through on a GPU. **/
    const kernel::osl::Groups * groups() const;

    /** The groups as they were placed, whose arrays lie in the device's memory. **/
    const kernel::osl::Groups & placed() const {
        return placed_;
    }

 private:
    /** Copies the values into a buffer of the device's, kept while this lives, and views it. **/
    template <typename T>
    kernel::Array<T> held(const std::vector<T> & values);

    /** Copies the groups as placed into the device's memory, where groups() finds them. **/
    void place();

    device::Device & device_;
    const Library & library_;
    kernel::osl::Groups placed_{};
    std::vector<boost::shared_ptr<device::Buffer>> buffers_;
    boost::shared_ptr<device::Buffer> labels_;
    boost::shared_ptr<device::Buffer> surfaces_;
    boost::shared_ptr<device::Buffer> groups_;
};

};  // namespace v3d::moya::osl
