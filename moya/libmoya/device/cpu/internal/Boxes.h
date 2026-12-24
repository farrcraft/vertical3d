/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/kernel/geometry/Ray.h>

#if defined(MOYA_CPU_SSE42) || defined(MOYA_CPU_AVX2) || defined(MOYA_CPU_AVX512)
#include <immintrin.h>
#elifdef MOYA_CPU_NEON_INTRINSICS
#include <arm_neon.h>
#endif

#include <cstddef>
#include <cstdint>
#include <limits>

/**
 * What only the CPU's libraries compile, each for its own instruction set. Nothing outside them
 * includes these headers, so no instruction one library uses reaches another.
 **/
namespace v3d::moya::device::cpu::internal {

/**
 * A ray made ready for box tests, once for every node it reaches. Each axis names the planes a
 * ray running down it meets first and last, so a box is entered at its near planes and left at
 * its far ones whatever the direction's sign.
 **/
struct Reach {
    float origin[3] { 0.0F, 0.0F, 0.0F };
    float inverse[3] { 0.0F, 0.0F, 0.0F };
    bool backwards[3] { false, false, false };

    static Reach of(const kernel::geometry::Ray & ray) {
        Reach out;
        for (int axis = 0; axis < 3; ++axis) {
            out.origin[axis] = ray.origin[axis];
            out.inverse[axis] = 1.0F / ray.direction[axis];
            // the sign of a direction of zero, through its inverse's, so -0 runs backwards
            out.backwards[axis] = out.inverse[axis] < 0.0F;
        }
        return out;
    }
};

/**
 * Widens a box's far distance so that rounding in the three subtractions and products of a slab
 * test never misses a box the ray grazes, by Ize's bound of 1 + 2 gamma(3).
 **/
inline constexpr float kFarScale = 1.0F + (2.0F * ((3.0F * 5.96046448e-8F) / (1.0F - (3.0F * 5.96046448e-8F))));

/**
 * A moving node as it stands at a time, each child's box interpolated between the ends of its
 * range. A child whose range does not hold the time is left empty, so no ray reaches it.
 **/
inline Node at(const MotionNode & node, float time) {
    Node out;
    for (std::uint32_t slot = 0; slot < kWidth; ++slot) {
        out.child[slot] = node.child[slot];
        out.count[slot] = node.count[slot];
        const bool held = time >= node.begin[slot] && time <= node.end[slot];
        const float span = node.end[slot] - node.begin[slot];
        const float along = held && span > 0.0F ? (time - node.begin[slot]) / span : 0.0F;
        const auto lerp = [&](const float * start, const float * end, float empty) {
            return held ? start[slot] + ((end[slot] - start[slot]) * along) : empty;
        };
        constexpr float kFar = std::numeric_limits<float>::infinity();
        out.lowerX[slot] = lerp(node.lowerX, node.endLowerX, kFar);
        out.lowerY[slot] = lerp(node.lowerY, node.endLowerY, kFar);
        out.lowerZ[slot] = lerp(node.lowerZ, node.endLowerZ, kFar);
        out.upperX[slot] = lerp(node.upperX, node.endUpperX, -kFar);
        out.upperY[slot] = lerp(node.upperY, node.endUpperY, -kFar);
        out.upperZ[slot] = lerp(node.upperZ, node.endUpperZ, -kFar);
    }
    return out;
}

/** The planes of one axis of a node, near first, for a ray running down it either way. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the near planes, then the far
inline void planes(const Node & node, int axis, bool backwards, const float *& near, const float *& far) {
    const float * lower = node.lowerZ;
    const float * upper = node.upperZ;
    switch (axis) {
        case 0:
            lower = node.lowerX;
            upper = node.upperX;
            break;
        case 1:
            lower = node.lowerY;
            upper = node.upperY;
            break;
        default:
            break;
    }
    near = backwards ? upper : lower;
    far = backwards ? lower : upper;
}

#ifdef MOYA_CPU_SSE42

/**
 * The children of a node whose boxes the ray enters within [start, end], one bit each, with the
 * distance it enters each at. An empty child's near plane lies beyond its far one, so no ray
 * reaches it. A product that is not a number, from a ray on a box's plane running along it, is
 * passed over by each maximum and minimum, which keep their second operand.
 **/
inline std::uint32_t reach(const Node & node, const Reach & ray, float start, float end, float * entry) {
    std::uint32_t mask = 0;
    for (int half = 0; half < 2; ++half) {
        const std::ptrdiff_t offset = static_cast<std::ptrdiff_t>(half) * 4;
        __m128 enter = _mm_set1_ps(start);
        __m128 leave = _mm_set1_ps(end);
        for (int axis = 0; axis < 3; ++axis) {
            const float * near = nullptr;
            const float * far = nullptr;
            planes(node, axis, ray.backwards[axis], near, far);
            const __m128 origin = _mm_set1_ps(ray.origin[axis]);
            const __m128 inverse = _mm_set1_ps(ray.inverse[axis]);
            const __m128 nearT = _mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(near + offset), origin), inverse);
            const __m128 farT = _mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(far + offset), origin), inverse), _mm_set1_ps(kFarScale));
            enter = _mm_max_ps(nearT, enter);
            leave = _mm_min_ps(farT, leave);
        }
        _mm_storeu_ps(entry + offset, enter);
        mask |= static_cast<std::uint32_t>(_mm_movemask_ps(_mm_cmple_ps(enter, leave))) << (half * 4);
    }
    return mask;
}

#elif defined(MOYA_CPU_AVX2) || defined(MOYA_CPU_AVX512)

/**
 * The children of a node whose boxes the ray enters within [start, end], one bit each, with the
 * distance it enters each at. An empty child's near plane lies beyond its far one, so no ray
 * reaches it. A product that is not a number, from a ray on a box's plane running along it, is
 * passed over by each maximum and minimum, which keep their second operand.
 **/
inline std::uint32_t reach(const Node & node, const Reach & ray, float start, float end, float * entry) {
    __m256 enter = _mm256_set1_ps(start);
    __m256 leave = _mm256_set1_ps(end);
    for (int axis = 0; axis < 3; ++axis) {
        const float * near = nullptr;
        const float * far = nullptr;
        planes(node, axis, ray.backwards[axis], near, far);
        const __m256 origin = _mm256_set1_ps(ray.origin[axis]);
        const __m256 inverse = _mm256_set1_ps(ray.inverse[axis]);
        const __m256 nearT = _mm256_mul_ps(_mm256_sub_ps(_mm256_loadu_ps(near), origin), inverse);
        const __m256 farT = _mm256_mul_ps(_mm256_mul_ps(_mm256_sub_ps(_mm256_loadu_ps(far), origin), inverse), _mm256_set1_ps(kFarScale));
        enter = _mm256_max_ps(nearT, enter);
        leave = _mm256_min_ps(farT, leave);
    }
    _mm256_storeu_ps(entry, enter);
    return static_cast<std::uint32_t>(_mm256_movemask_ps(_mm256_cmp_ps(enter, leave, _CMP_LE_OQ)));
}

#elifdef MOYA_CPU_NEON_INTRINSICS

/**
 * The children of a node whose boxes the ray enters within [start, end], one bit each, with the
 * distance it enters each at. An empty child's near plane lies beyond its far one, so no ray
 * reaches it. A product that is not a number, from a ray on a box's plane running along it, is
 * passed over by each maximum and minimum, which give the operand that is a number.
 *
 * It is written with Advanced SIMD's intrinsics, for moya_bench_boxes to time against the function
 * below. Only that program's script defines MOYA_CPU_NEON_INTRINSICS. Where a distance is zero its
 * sign can differ from the other functions', and no comparison tells the two apart.
 **/
inline std::uint32_t reach(const Node & node, const Reach & ray, float start, float end, float * entry) {
    float32x4_t enter[2] { vdupq_n_f32(start), vdupq_n_f32(start) };
    float32x4_t leave[2] { vdupq_n_f32(end), vdupq_n_f32(end) };
    for (int axis = 0; axis < 3; ++axis) {
        const float * near = nullptr;
        const float * far = nullptr;
        planes(node, axis, ray.backwards[axis], near, far);
        const float32x4_t origin = vdupq_n_f32(ray.origin[axis]);
        const float32x4_t inverse = vdupq_n_f32(ray.inverse[axis]);
        for (int half = 0; half < 2; ++half) {
            const std::ptrdiff_t offset = static_cast<std::ptrdiff_t>(half) * 4;
            const float32x4_t nearT = vmulq_f32(vsubq_f32(vld1q_f32(near + offset), origin), inverse);
            const float32x4_t farT = vmulq_n_f32(vmulq_f32(vsubq_f32(vld1q_f32(far + offset), origin), inverse), kFarScale);
            enter[half] = vmaxnmq_f32(nearT, enter[half]);
            leave[half] = vminnmq_f32(farT, leave[half]);
        }
    }
    vst1q_f32(entry, enter[0]);
    vst1q_f32(entry + 4, enter[1]);
    // each child's comparison is narrowed to 16 bits, keeps its own bit, and the bits are summed
    constexpr std::uint16_t kBits[kWidth] { 1U, 2U, 4U, 8U, 16U, 32U, 64U, 128U };
    const uint16x8_t reached = vcombine_u16(vmovn_u32(vcleq_f32(enter[0], leave[0])), vmovn_u32(vcleq_f32(enter[1], leave[1])));
    return vaddvq_u16(vandq_u16(reached, vld1q_u16(kBits)));
}

#else

/**
 * The children of a node whose boxes the ray enters within [start, end], one bit each, with the
 * distance it enters each at. An empty child's near plane lies beyond its far one, so no ray
 * reaches it. A product that is not a number, from a ray on a box's plane running along it, is
 * passed over by each maximum and minimum, which keep their second operand.
 *
 * It uses no intrinsics, and the compiler vectorises its loops over the children with the
 * processor's own instructions. Each maximum and minimum is a comparison that keeps its second
 * operand when it fails, as the x86 instructions do, so every instruction set reaches the same
 * children at the same distances.
 **/
inline std::uint32_t reach(const Node & node, const Reach & ray, float start, float end, float * entry) {
    float enter[kWidth];
    float leave[kWidth];
    for (std::uint32_t slot = 0; slot < kWidth; ++slot) {
        enter[slot] = start;
        leave[slot] = end;
    }
    for (int axis = 0; axis < 3; ++axis) {
        const float * near = nullptr;
        const float * far = nullptr;
        planes(node, axis, ray.backwards[axis], near, far);
        const float origin = ray.origin[axis];
        const float inverse = ray.inverse[axis];
        for (std::uint32_t slot = 0; slot < kWidth; ++slot) {
            const float nearT = (near[slot] - origin) * inverse;
            const float farT = ((far[slot] - origin) * inverse) * kFarScale;
            enter[slot] = nearT > enter[slot] ? nearT : enter[slot];
            leave[slot] = farT < leave[slot] ? farT : leave[slot];
        }
    }
    std::uint32_t mask = 0;
    for (std::uint32_t slot = 0; slot < kWidth; ++slot) {
        entry[slot] = enter[slot];
        mask |= (enter[slot] <= leave[slot] ? 1U : 0U) << slot;
    }
    return mask;
}

#endif

};  // namespace v3d::moya::device::cpu::internal
