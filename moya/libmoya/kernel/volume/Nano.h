/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

/*
 * NanoVDB's grids, as kernel code reads them. NanoVDB marks its functions __hostdev__, which it
 * defines for the same compilers MOYA_KERNEL is defined for, so its lookups run wherever kernel
 * code does. Kernel code includes NanoVDB through this header alone.
 *
 * MSVC reports code it cannot reach in NanoVDB's headers once it inlines them. Its level for
 * external headers does not cover that warning, so it is switched off around them. nvcc with MSVC
 * as its host reports each of NanoVDB's pragmas for nvcc's own front end as unrecognized, 161, so
 * that warning is switched off around them too.
 */
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4702)
#endif
#ifdef __CUDACC__
#pragma nv_diag_suppress 161
#endif
#include <nanovdb/NanoVDB.h>
#ifdef __CUDACC__
#pragma nv_diag_default 161
#endif
#ifdef _MSC_VER
#pragma warning(pop)
#endif
