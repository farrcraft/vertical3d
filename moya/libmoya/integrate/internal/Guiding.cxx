/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Guiding.h>

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>  // IWYU pragma: keep - converting host() to a Device needs the whole type
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/guide/Field.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/guide/Field.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec3.hpp>

namespace v3d::moya::integrate::internal {

namespace {

/** The samples a pixel holds at the first update after held: the next power of two above it. **/
std::uint64_t nextUpdate(std::uint32_t held) {
    return std::bit_ceil(std::uint64_t { held } + 1U);
}

/**
 * An array of the host's copied into a device's buffer, which is made again when it is too small,
 * and the array kernel code reads there. An empty array takes a buffer of one value.
 **/
template <typename T>
kernel::Array<T> copied(device::Device & device, boost::shared_ptr<device::Buffer> & buffer, const kernel::Array<T> & from) {
    const std::size_t bytes = std::max<std::size_t>(from.size, 1U) * sizeof(T);
    if (!buffer || buffer->bytes() < bytes) {
        buffer.reset();
        buffer = device.allocate(bytes);
    }
    if (from.size != 0U) {
        device.upload(*buffer, from.data, std::size_t { from.size } * sizeof(T));
    }
    return kernel::Array<T> { .data = device::view<T>(*buffer).data, .size = from.size };
}

/** What a device's buffer holds, in an array of count values. **/
template <typename T>
std::vector<T> fetched(device::Device & device, const boost::shared_ptr<device::Buffer> & buffer, std::uint32_t count) {
    std::vector<T> out(count);
    if (count != 0U) {
        device.download(*buffer, out.data(), out.size() * sizeof(T));
    }
    return out;
}

};  // namespace

Guiding::Guiding(device::Device & device, const accel::Box & bounds, std::uint32_t limit) :
    device_(&device), field_(bounds.empty() ? glm::vec3 { 0.0F } : bounds.lower, bounds.empty() ? glm::vec3 { 0.0F } : bounds.upper), limit_(limit) {
    settle(0U);
}

Guiding::Guiding(device::Device & device, guide::Field field, std::uint32_t limit) : device_(&device), field_(std::move(field)), limit_(limit) {
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the limit, then the samples held
std::optional<Guiding> Guiding::read(device::Device & device, std::span<const std::uint32_t> words, std::uint32_t limit, std::uint32_t held) {
    std::optional<guide::Field> field = guide::Field::read(words);
    if (!field) {
        return std::nullopt;
    }
    Guiding out(device, std::move(*field), limit);
    out.settle(held);
    return out;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the first sample, then the count
std::uint32_t Guiding::before(std::uint32_t first, std::uint32_t count) const {
    const std::uint64_t next = nextUpdate(first);
    if (field_.frozen() || next > limit_) {
        return count;
    }
    return static_cast<std::uint32_t>(std::min<std::uint64_t>(count, next - first));
}

bool Guiding::hosted() const {
    return static_cast<device::Device *>(&device_->host()) == device_;
}

kernel::guide::Field Guiding::view() {
    if (hosted()) {
        return field_.view();
    }
    if (stale_) {
        const kernel::guide::Field host = field_.view();
        copy_ = kernel::guide::Field { .lower = host.lower,
            .side = host.side,
            .space = copied(*device_, space_, host.space),
            .sampling = copied(*device_, sampling_, host.sampling),
            .training = copied(*device_, training_, host.training),
            .sums = copied(*device_, sums_, host.sums),
            .counts = copied(*device_, counts_, host.counts) };
        stale_ = false;
    }
    return copy_;
}

void Guiding::pulled() {
    if (hosted() || field_.frozen() || stale_) {
        return;
    }
    field_.restore(guide::Field::Taken { .sums = fetched<std::uint64_t>(*device_, sums_, copy_.sums.size),
        .counts = fetched<std::uint64_t>(*device_, counts_, copy_.counts.size) });
}

void Guiding::sampled(std::uint32_t held) {
    if (!field_.frozen() && std::has_single_bit(held) && held <= limit_) {
        // the iteration that ends at a power of two began at the one before it, or at none
        field_.update(std::max(held / 2U, 1U));
        stale_ = true;
    }
    settle(held);
}

void Guiding::settle(std::uint32_t held) {
    if (!field_.frozen() && nextUpdate(held) > limit_) {
        field_.freeze();
        stale_ = true;
    }
}

};  // namespace v3d::moya::integrate::internal
