/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Guiding.h>

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/guide/Field.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include <glm/vec3.hpp>

namespace v3d::moya::integrate::internal {

namespace {

/** The samples a pixel holds at the first update after held: the next power of two above it. **/
std::uint64_t nextUpdate(std::uint32_t held) {
    return std::bit_ceil(std::uint64_t { held } + 1U);
}

};  // namespace

Guiding::Guiding(const accel::Box & bounds, std::uint32_t limit) :
    field_(bounds.empty() ? glm::vec3 { 0.0F } : bounds.lower, bounds.empty() ? glm::vec3 { 0.0F } : bounds.upper), limit_(limit) {
    settle(0U);
}

Guiding::Guiding(guide::Field field, std::uint32_t limit) : field_(std::move(field)), limit_(limit) {
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the limit, then the samples held
std::optional<Guiding> Guiding::read(std::span<const std::uint32_t> words, std::uint32_t limit, std::uint32_t held) {
    std::optional<guide::Field> field = guide::Field::read(words);
    if (!field) {
        return std::nullopt;
    }
    Guiding out(std::move(*field), limit);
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

void Guiding::sampled(std::uint32_t held) {
    if (!field_.frozen() && std::has_single_bit(held) && held <= limit_) {
        // the iteration that ends at a power of two began at the one before it, or at none
        field_.update(std::max(held / 2U, 1U));
    }
    settle(held);
}

void Guiding::settle(std::uint32_t held) {
    if (!field_.frozen() && nextUpdate(held) > limit_) {
        field_.freeze();
    }
}

};  // namespace v3d::moya::integrate::internal
