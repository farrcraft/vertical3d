/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::geometry {
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::device {

class Device;

/**
 * A copy of every geometry's primitives in a device's memory, as a traversal reads them at a ray's
 * time.
 **/
class HeldPrimitives final {
 public:
    /** Copies the prototypes' primitives into the device's memory. **/
    HeldPrimitives(Device & device, const geometry::Prototypes & prototypes);

    /** The primitives as kernel code reads them, for as long as this copy lives. **/
    const kernel::geometry::Primitives & view() const {
        return view_;
    }

 private:
    boost::shared_ptr<Buffer> points_;
    boost::shared_ptr<Buffer> widths_;
    boost::shared_ptr<Buffer> quadrics_;
    boost::shared_ptr<Buffer> controls_;
    boost::shared_ptr<Buffer> ends_;
    boost::shared_ptr<Buffer> times_;
    boost::shared_ptr<Buffer> geometries_;
    kernel::geometry::Primitives view_;
};

};  // namespace v3d::moya::device
