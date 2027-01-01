/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <scripts/portable/metal/edge/Crossings.h>

#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace v3d::trial {

namespace {

constexpr int kCount = 1 << 18;

std::uint32_t exactSign(float a, float b, float c, float d) {
    const double value = (static_cast<double>(a) * b) - (static_cast<double>(c) * d);
    if (value < 0.0) {
        return 1U;
    }
    return value > 0.0 ? 2U : 0U;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - a triangle's three points, in order
std::uint32_t exactSigns(const float * a, const float * b, const float * c) {
    return exactSign(c[0], b[1], c[1], b[0]) | (exactSign(a[0], c[1], a[1], c[0]) << 2U) | (exactSign(b[0], a[1], b[1], a[0]) << 4U);
}

/** Whether three signs are a miss: two of them differ, or all are zero. **/
bool misses(std::uint32_t signs) {
    bool below = false;
    bool above = false;
    for (std::uint32_t at = 0; at < 3U; ++at) {
        const std::uint32_t sign = (signs >> (2U * at)) & 3U;
        below = below || sign == 1U;
        above = above || sign == 2U;
    }
    return below == above;
}

};  // namespace

bool Crossings::slips(std::uint32_t signs) {
    return misses(signs & 63U) && misses(signs >> 6U);
}

std::vector<Crossings> Crossings::make() {
    const std::vector<std::pair<std::string, float>> kinds { { "on an edge exactly", 1.0F }, { "within a rounding of an edge", 1.0F },
        { "a few roundings from an edge", 1.0F }, { "within a rounding, scaled by 1e-17", 1.0e-17F } };
    std::vector<Crossings> out;
    std::mt19937 random(7);
    std::uniform_real_distribution<float> unit(-1.0F, 1.0F);
    for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
        Crossings some;
        some.name = kinds[kind].first;
        const float scale = kinds[kind].second;
        for (int i = 0; i < kCount; ++i) {
            Crossing at {};
            float along = 0.0F;
            if (kind == 0) {
                // whole numbers, whose products are exact
                at.a[0] = static_cast<float>(static_cast<int>(random() % 2001U) - 1000);
                at.a[1] = static_cast<float>(static_cast<int>(random() % 2001U) - 1000);
                along = static_cast<float>(1U + (random() % 7U));
            } else {
                at.a[0] = unit(random) * scale;
                at.a[1] = unit(random) * scale;
                along = std::fabs(unit(random)) + 0.1F;
            }
            for (int axis = 0; axis < 2; ++axis) {
                at.b[axis] = -at.a[axis] * along;
            }
            if (kind == 2) {
                for (std::uint32_t step = random() % 4U; step > 0; --step) {
                    at.b[0] = std::nextafter(at.b[0], 2.0F);
                }
            }
            // to the left and to the right of the edge, across its direction
            const float across[2] { -(at.b[1] - at.a[1]), at.b[0] - at.a[0] };
            for (int axis = 0; axis < 2; ++axis) {
                at.left[axis] = across[axis] * (0.2F + std::fabs(unit(random)));
                at.right[axis] = -across[axis] * (0.2F + std::fabs(unit(random)));
            }
            some.crossings.push_back(at);
            some.exact.push_back(exactSigns(at.a, at.b, at.left) | (exactSigns(at.b, at.a, at.right) << 6U));
        }
        out.push_back(std::move(some));
    }
    return out;
}

};  // namespace v3d::trial
