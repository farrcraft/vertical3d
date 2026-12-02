/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/integrate/PathState.h>

#include <cstddef>
#include <cstdint>

namespace v3d::moya::device::hip::stages {

/** The alignment of each of a wave's arrays of path state, in bytes. **/
inline constexpr std::size_t kArrayAlignment = 256;

/**
 * A wave's path states as the HIP device lays them out: one array for each field MOYA_PATH_FIELDS
 * declares, each as long as the wave holds paths, one after another in one buffer. A path's state
 * is the element at its index in every array, so neighbouring threads read neighbouring values of
 * a field.
 **/
struct PathArrays {
#define MOYA_HIP_PATH_ARRAY(type, name) kernel::Array<type> name;
    MOYA_PATH_FIELDS(MOYA_HIP_PATH_ARRAY)
#undef MOYA_HIP_PATH_ARRAY

    /** The bytes the arrays of a number of paths take, each aligned to kArrayAlignment. **/
    static std::size_t bytes(std::uint32_t paths) {
        std::size_t total = 0;
#define MOYA_HIP_PATH_BYTES(type, name) total = aligned(total) + (sizeof(type) * paths);
        MOYA_PATH_FIELDS(MOYA_HIP_PATH_BYTES)
#undef MOYA_HIP_PATH_BYTES
        return total;
    }

    /** The arrays of a number of paths, laid out as bytes() counts them from an address. **/
    static PathArrays laidOut(void * base, std::uint32_t paths) {
        PathArrays out;
        std::byte * const start = static_cast<std::byte *>(base);
        std::size_t offset = 0;
#define MOYA_HIP_PATH_PLACE(type, name)                                                                  \
    offset = aligned(offset);                                                                            \
    out.name = kernel::Array<type> { .data = reinterpret_cast<type *>(start + offset), .size = paths }; \
    offset += sizeof(type) * paths;
        MOYA_PATH_FIELDS(MOYA_HIP_PATH_PLACE)
#undef MOYA_HIP_PATH_PLACE
        return out;
    }

 private:
    /** An offset rounded up to kArrayAlignment. **/
    static std::size_t aligned(std::size_t offset) {
        return (offset + kArrayAlignment - 1U) / kArrayAlignment * kArrayAlignment;
    }
};

};  // namespace v3d::moya::device::hip::stages
