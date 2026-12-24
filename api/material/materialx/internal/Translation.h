/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>

namespace v3d::material::materialx::internal {

/**
 * A surface shader's definition, the definition of its translation onto OpenPBR Surface, and the
 * inputs that pass to OpenPBR's as they are, in place of what the translation gives them.
 **/
struct Translation {
    /** The most inputs a translation passes. **/
    static constexpr std::size_t kMostPassed = 6;

    /**
     * An input of the shader, and the input of OpenPBR's it passes to. It passes when a node
     * feeds it, or when it is a boolean. A valued one passes its value too, and the shader's
     * default where none is given. With no input of the shader, OpenPBR's input takes the value
     * fixed.
     **/
    struct Passed {
        const char* from { nullptr };
        const char* to { nullptr };
        bool valued { false };
        const char* fixed { nullptr };
    };

    const char* definition { nullptr };
    const char* translator { nullptr };
    std::array<Passed, kMostPassed> passed {};
    /** An input the translation gives the same surface for whatever its value, or none. **/
    const char* either { nullptr };
};

};  // namespace v3d::material::materialx::internal
