/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/guide/Field.h>
#include <moya/libmoya/kernel/guide/Field.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate::internal {

/**
 * A guided render's field, and when it learns. The field is updated each time a pixel's samples
 * reach a power of two, 1, 2, 4 and on, from the samples of the iteration that ended there alone.
 * It is frozen after the last update at or below the limit, and paths then draw from it alone.
 * A limit of zero freezes the field before it learns anything.
 *
 * The host holds the field. A device that is not the host renders from its own copy, uploaded
 * whenever the host's has changed since. What its passes add to the copy is read back after each
 * pass, before the field is updated.
 **/
class Guiding final {
 public:
    /**
     * A field over the scene's bounds that has learned nothing, for a render on a device that
     * trains it to a limit of samples a pixel. A box that holds nothing gives a field over a cube
     * of side one about the origin.
     **/
    Guiding(device::Device & device, const accel::Box & bounds, std::uint32_t limit);

    /**
     * The field a checkpoint held, as Field::words() gave it, for a render on a device that holds
     * held samples a pixel, or none for words that do not hold a field.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the limit, then the samples held
    static std::optional<Guiding> read(device::Device & device, std::span<const std::uint32_t> words, std::uint32_t limit, std::uint32_t held);

    /**
     * The most samples a pass from first may take before the field's next update, or count when
     * the field is not updated within them.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the first sample, then the count
    std::uint32_t before(std::uint32_t first, std::uint32_t count) const;

    /** Updates the field when held, the samples a pixel holds, is an update's. **/
    void sampled(std::uint32_t held);

    /**
     * The field as kernel code reads it on the render's device. A device that is not the host is
     * given its copy, uploaded first when the host's field has changed since.
     **/
    kernel::guide::Field view();

    /**
     * Brings what a pass added to a device's copy of the field into the host's, while the field
     * trains. The host's own passes add to its field directly.
     **/
    void pulled();

    /** What the field has taken since its last update, and puts it back. **/
    guide::Field::Taken taken() const {
        return field_.taken();
    }
    void restore(const guide::Field::Taken & taken) {
        field_.restore(taken);
        stale_ = true;
    }

    /** Whether the field still trains. **/
    bool trains() const {
        return !field_.frozen();
    }

    /** The field as Field::words() gives it. **/
    std::vector<std::uint32_t> words() const {
        return field_.words();
    }

 private:
    Guiding(device::Device & device, guide::Field field, std::uint32_t limit);

    /** Whether the render's device is the host, which reads the host's field itself. **/
    bool hosted() const;

    /** Freezes the field once no update at or below the limit lies past held. **/
    void settle(std::uint32_t held);

    device::Device * device_ { nullptr };
    guide::Field field_;
    std::uint32_t limit_ { 0 };

    /**
     * A device's copy of the field's arrays, and the field as kernel code reads it there. stale_
     * says the host's field changed after the copy was made.
     **/
    boost::shared_ptr<device::Buffer> space_;
    boost::shared_ptr<device::Buffer> sampling_;
    boost::shared_ptr<device::Buffer> training_;
    boost::shared_ptr<device::Buffer> sums_;
    boost::shared_ptr<device::Buffer> counts_;
    kernel::guide::Field copy_;
    bool stale_ { true };
};

};  // namespace v3d::moya::integrate::internal
