/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::device::cuda {

/**
 * The direct callables every pipeline of a GPU links, from modules of PTX. A program calls a
 * callable by its place among callables. A function a module calls and does not define is found
 * in another of the modules when a pipeline is linked, so each module holds at least one callable,
 * which keeps it in the pipeline.
 **/
struct CallablesInput {
    /** A direct callable: the module that defines it, by its place among modules, and its name. **/
    struct Callable {
        std::uint32_t module { 0 };
        std::string function;
    };

    /** The text of each module of PTX. **/
    std::vector<std::string> modules;

    std::vector<Callable> callables;
};

};  // namespace v3d::moya::device::cuda
