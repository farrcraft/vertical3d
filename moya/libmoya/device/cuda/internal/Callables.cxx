/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/Callables.h>

#include <optix_stubs.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/internal/Programs.h>

#include <array>
#include <cstddef>
#include <expected>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::device::cuda::internal {

Callables::Callables(OptixDeviceContext context) : context_(context) {
}

Callables::~Callables() {
    release(groups_, modules_, {});
}

std::expected<void, v3d::type::Failure> Callables::make(const CallablesInput & input) {
    std::map<std::string, OptixModule> modules;
    std::vector<OptixProgramGroup> groups;
    // what this call made is given back if it fails, and what was held stays
    const auto failed = [&](std::unexpected<v3d::type::Failure> why) {
        release(groups, modules, modules_);
        return why;
    };
    const OptixModuleCompileOptions options = Programs::moduleOptions();
    const OptixPipelineCompileOptions pipeline = Programs::pipelineOptions();
    std::array<char, kLog> log {};
    std::vector<OptixModule> placed;
    placed.reserve(input.modules.size());
    for (std::size_t i = 0; i < input.modules.size(); ++i) {
        const std::string & text = input.modules[i];
        if (const auto held = modules_.find(text); held != modules_.end()) {
            modules.emplace(text, held->second);
        } else if (const auto made = modules.find(text); made == modules.end()) {
            std::size_t written = log.size();
            OptixModule module = nullptr;
            if (const OptixResult result = optixModuleCreate(context_, &options, &pipeline, text.data(), text.size(), log.data(), &written, &module);
                result != OPTIX_SUCCESS) {
                return failed(compileFailed("module " + std::to_string(i) + " of the callables is not compiled", result, log, written));
            }
            modules.emplace(text, module);
        }
        placed.push_back(modules.at(text));
    }
    const OptixProgramGroupOptions groupOptions {};
    for (const CallablesInput::Callable & callable : input.callables) {
        if (callable.module >= placed.size()) {
            return failed(v3d::type::fail("the callable " + callable.function + " names module " + std::to_string(callable.module) + " of " +
                std::to_string(placed.size())));
        }
        OptixProgramGroupDesc description {};
        description.kind = OPTIX_PROGRAM_GROUP_KIND_CALLABLES;
        description.callables.moduleDC = placed[callable.module];
        description.callables.entryFunctionNameDC = callable.function.c_str();
        std::size_t written = log.size();
        OptixProgramGroup group = nullptr;
        if (const OptixResult result = optixProgramGroupCreate(context_, &description, 1, &groupOptions, log.data(), &written, &group);
            result != OPTIX_SUCCESS) {
            return failed(compileFailed("finding the callable " + callable.function, result, log, written));
        }
        groups.push_back(group);
    }
    release(groups_, modules_, modules);
    groups_ = std::move(groups);
    modules_ = std::move(modules);
    return {};
}

void Callables::release(std::vector<OptixProgramGroup> & groups, std::map<std::string, OptixModule> & modules,
    const std::map<std::string, OptixModule> & kept) noexcept {
    // nothing can be done about groups or modules OptiX will not destroy
    for (OptixProgramGroup group : groups) {
        static_cast<void>(optixProgramGroupDestroy(group));
    }
    groups.clear();
    for (const auto & [text, module] : modules) {
        if (!kept.contains(text)) {
            static_cast<void>(optixModuleDestroy(module));
        }
    }
    modules.clear();
}

};  // namespace v3d::moya::device::cuda::internal
