/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

/**
 * Included before every source of the module for Blender. Blender's TBB includes windows.h, whose
 * near and far are macros of nothing, from OpenUSD's Hydra headers. moya's headers name values
 * near and far, so the macros are taken away once windows.h has been read, and its include guard
 * keeps them away. It is read lean, as TBB reads it, since the whole of windows.h defines
 * interface, which OpenUSD names a token.
 **/
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef near
#undef far
