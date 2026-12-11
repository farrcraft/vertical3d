/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/ShadingSystem.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

/**
 * A render's groups of OSL shaders made again for OptiX, and the tables a GPU runs them by, as
 * kernel::osl::Groups holds them. The group of a number is the kernel's group of that number.
 *
 * Each group made for OptiX whose data fits in kernel::osl::kGroupDataBytes is the pipeline's
 * direct callable kernel::osl::kFirstGroupCallable and then its place among programs(). Any other
 * group has callable 0. A GPU does not run it, and it gives its outputs' defaults there. unrun()
 * says why for each such group but a displacement's, which the host runs.
 **/
class Callables final {
 public:
    /** A group a GPU does not run, by its number, and why. **/
    struct Unrun {
        std::uint32_t group { 0 };
        std::string why;
    };

    /**
     * Makes each group again through a shading system for OptiX. A group the earlier callables
     * made again is taken from them, made as it was.
     *
     * @param system a shading system ShadingSystem::makeOptix() made
     * @param groups each group, by its number, made for the CPU
     * @param earlier the callables of the build before, made through the same shading system, or
     *        null
     * @return the callables, or why there are none: the shading system holds no operations or
     *         services compiled to PTX
     **/
    [[nodiscard]] static std::expected<Callables, v3d::type::Failure> make(const boost::shared_ptr<ShadingSystem> & system,
        const std::vector<boost::shared_ptr<const Group>> & groups, const Callables * earlier = nullptr);

    /** OSL's own operations, compiled to PTX, which every group's PTX calls. **/
    const std::string & operations() const {
        return operations_;
    }

    /** moya's services to OSL, compiled to PTX, which hold the first two callables. **/
    const std::string & services() const {
        return services_;
    }

    /** The PTX of each group a GPU runs, in the order of its callables. **/
    const std::vector<Program> & programs() const {
        return programs_;
    }

    /** Each group, by its number, as kernel::osl::Groups::groups holds it. **/
    const std::vector<kernel::osl::Group> & groups() const {
        return groups_;
    }

    /** 1 for each float of the inputs held as an integer, as kernel::osl::Groups holds them. **/
    const std::vector<std::uint32_t> & integerInputs() const {
        return integerInputs_;
    }

    /** The groups' outputs, as kernel::osl::Groups holds them. **/
    const std::vector<kernel::osl::Groups::Output> & outputs() const {
        return outputs_;
    }

    /**
     * The callables a CUDA GPU's pipelines link to run the groups. The modules are the services',
     * the operations' and each program's, in that order. The callables are the services' globals
     * and flattening callables, at kernel::osl::kGlobalsCallable and kFlattenCallable, then each
     * program's, then one of the operations', which keeps their module in the pipeline.
     **/
    device::cuda::CallablesInput input() const;

    /** Each group a GPU does not run, but for a displacement's, in the order of their numbers. **/
    const std::vector<Unrun> & unrun() const {
        return unrun_;
    }

 private:
    /** A group for the CPU, the same group made again for OptiX, and why it was not. **/
    struct Twin {
        boost::shared_ptr<const Group> cpu;
        boost::shared_ptr<const Group> optix;
        std::string why;
    };

    /** The twin of a group, made again, or taken from the earlier callables. **/
    Twin twinOf(const boost::shared_ptr<const Group> & group, const Callables * earlier) const;

    /** Adds a group to the tables, as the kernel runs it. **/
    void add(std::uint32_t number, const Twin & twin);

    boost::shared_ptr<ShadingSystem> system_;
    std::string operations_;
    std::string services_;
    std::vector<Twin> twins_;
    std::vector<Program> programs_;
    std::vector<kernel::osl::Group> groups_;
    std::vector<std::uint32_t> integerInputs_;
    std::vector<kernel::osl::Groups::Output> outputs_;
    std::vector<Unrun> unrun_;
};

};  // namespace v3d::moya::osl
