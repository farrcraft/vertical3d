/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Parameter.h>

#include <cstddef>

namespace v3d::moya::osl::library {

/**
 * A compiled shader as OSL's query reads it. Each pointer lives until the call that gives it
 * returns.
 **/
struct Shader {
    /** The name its source gives it. **/
    const char * name { nullptr };

    /**
     * The kind of shader, as its source declares it: `shader`, `surface`, `displacement` or
     * `volume`.
     **/
    const char * kind { nullptr };

    const Parameter * parameters { nullptr };
    std::size_t count { 0 };
};

};  // namespace v3d::moya::osl::library
