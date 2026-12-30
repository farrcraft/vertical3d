/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::geometry {

/**
 * A scene's prototypes in a device's memory as shading reads them: every geometry in its own space
 * at each sample, the instances that place them with their keys, and the primvars shading reads.
 * A colour primvar, and a material's colour, is converted into ACEScg from the space it names. One
 * in a space the configuration lacks is read in the working space, and notes() says why.
 *
 * It is held apart from any device's traversal, so a hit from any traversal of the same
 * prototypes is shaded alike. It reads the device's memory, so the device outlives it.
 **/
class Surfaces final {
 public:
    Surfaces(device::Device & device, const Prototypes & prototypes, const v3d::colour::Config & config);

    /** The surfaces, as kernel code reads them. **/
    kernel::surface::Surfaces view() const;

    /** Why each space a colour names that the configuration lacks is read as the working one. **/
    const std::vector<std::string> & notes() const {
        return notes_;
    }

 private:
    boost::shared_ptr<device::Buffer> points_;
    boost::shared_ptr<device::Buffer> widths_;
    boost::shared_ptr<device::Buffer> quadrics_;
    boost::shared_ptr<device::Buffer> controls_;
    boost::shared_ptr<device::Buffer> ends_;
    boost::shared_ptr<device::Buffer> times_;
    boost::shared_ptr<device::Buffer> faces_;
    boost::shared_ptr<device::Buffer> geometries_;
    boost::shared_ptr<device::Buffer> keys_;
    boost::shared_ptr<device::Buffer> instances_;
    boost::shared_ptr<device::Buffer> byId_;
    boost::shared_ptr<device::Buffer> primvars_;
    boost::shared_ptr<device::Buffer> faceSlots_;
    boost::shared_ptr<device::Buffer> slotMaterials_;
    boost::shared_ptr<device::Buffer> materials_;
    boost::shared_ptr<device::Buffer> instructions_;
    boost::shared_ptr<device::Buffer> programValues_;
    boost::shared_ptr<device::Buffer> values_;
    float open_ { 0.0F };
    float close_ { 0.0F };
    bool media_ { false };
    bool casters_ { false };
    bool figures_ { false };
    bool blends_ { false };
    std::vector<std::string> notes_;
};

};  // namespace v3d::moya::geometry
