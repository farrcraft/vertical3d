/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>

#include <expected>
#include <map>
#include <string>
#include <vector>

namespace v3d::moya::device::cuda::internal {

/**
 * A GPU's direct callables, which every pipeline of its programs links: the modules of PTX that
 * define them, and a program group of each callable, in their order.
 *
 * Every call is made with the GPU's context current, and the callables are deleted with it current
 * too, once no pipeline links them.
 **/
class Callables final {
 public:
    explicit Callables(OptixDeviceContext context);
    ~Callables();
    Callables(const Callables &) = delete;
    Callables & operator=(const Callables &) = delete;
    Callables(Callables &&) = delete;
    Callables & operator=(Callables &&) = delete;

    /**
     * Makes the callables of an input in place of those held. A module of the same text as one
     * held is kept, and every other module is compiled. No pipeline links the callables held.
     *
     * @return nothing, or why OptiX did not compile a module or find a callable, or a callable
     *         names a module the input does not hold, which leaves the callables as they were
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> make(const CallablesInput & input);

    /** The program group of each callable, in order. **/
    const std::vector<OptixProgramGroup> & groups() const {
        return groups_;
    }

 private:
    /** Gives back program groups and the modules of a map that are not in another. **/
    static void release(std::vector<OptixProgramGroup> & groups, std::map<std::string, OptixModule> & modules,
        const std::map<std::string, OptixModule> & kept) noexcept;

    OptixDeviceContext context_;

    /** Each module, by its text. **/
    std::map<std::string, OptixModule> modules_;

    std::vector<OptixProgramGroup> groups_;
};

};  // namespace v3d::moya::device::cuda::internal
