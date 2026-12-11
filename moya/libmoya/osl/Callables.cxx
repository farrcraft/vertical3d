/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Callables.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/ShadingSystem.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

namespace {

/** The services' callables that make a shading point's globals and flatten its closures. **/
constexpr const char * kGlobals = "__direct_callable__moya_globals";
constexpr const char * kFlatten = "__direct_callable__moya_flatten";

/** The callable OSL's operations define to be kept in a pipeline, which does nothing. **/
constexpr const char * kOperations = "__direct_callable__dummy_shadeops";

/** Where the services' module and the operations' lie among the modules, before the groups'. **/
constexpr std::uint32_t kServicesModule = 0;
constexpr std::uint32_t kOperationsModule = 1;

static_assert(kernel::osl::kGlobalsCallable == 0U && kernel::osl::kFlattenCallable == 1U && kernel::osl::kFirstGroupCallable == 2U,
    "input() gives the services' two callables first, then the groups'");

};  // namespace

std::expected<Callables, v3d::type::Failure> Callables::make(const boost::shared_ptr<ShadingSystem> & system,
    const std::vector<boost::shared_ptr<const Group>> & groups, const Callables * earlier) {
    std::expected<std::string, v3d::type::Failure> operations = system->operations();
    if (!operations) {
        return std::unexpected(operations.error());
    }
    std::expected<std::string, v3d::type::Failure> services = system->services();
    if (!services) {
        return std::unexpected(services.error());
    }
    Callables out;
    out.system_ = system;
    out.operations_ = std::move(*operations);
    out.services_ = std::move(*services);
    // the earlier callables' twins were made through another shading system when it differs
    const Callables * kept = earlier != nullptr && earlier->system_ == system ? earlier : nullptr;
    for (std::size_t i = 0; i < groups.size(); ++i) {
        out.twins_.push_back(out.twinOf(groups[i], kept));
        out.add(static_cast<std::uint32_t>(i), out.twins_.back());
    }
    return out;
}

device::cuda::CallablesInput Callables::input() const {
    device::cuda::CallablesInput out;
    out.modules.reserve(programs_.size() + 2U);
    out.modules.push_back(services_);
    out.modules.push_back(operations_);
    out.callables.push_back({ .module = kServicesModule, .function = kGlobals });
    out.callables.push_back({ .module = kServicesModule, .function = kFlatten });
    for (const Program & program : programs_) {
        out.callables.push_back({ .module = static_cast<std::uint32_t>(out.modules.size()), .function = program.entry });
        out.modules.push_back(program.ptx);
    }
    out.callables.push_back({ .module = kOperationsModule, .function = kOperations });
    return out;
}

Callables::Twin Callables::twinOf(const boost::shared_ptr<const Group> & group, const Callables * earlier) const {
    Twin out { .cpu = group, .optix = nullptr, .why = {} };
    if (!group) {
        out.why = "it was not made";
        return out;
    }
    // a displacement's group runs on the host alone
    if (group->origin() && group->origin()->description.displaces) {
        return out;
    }
    if (earlier != nullptr) {
        const auto found = std::ranges::find_if(earlier->twins_, [&](const Twin & twin) { return twin.cpu == group; });
        if (found != earlier->twins_.end()) {
            return *found;
        }
    }
    std::expected<boost::shared_ptr<const Group>, v3d::type::Failure> made = ShadingSystem::again(system_, *group);
    if (!made) {
        out.why = "OSL does not make it for OptiX: " + made.error().reason;
        return out;
    }
    out.optix = std::move(*made);
    return out;
}

void Callables::add(std::uint32_t number, const Twin & twin) {
    // the group's own floats and flags, as the CPU made it, when it was not made for OptiX
    const Group * shape = twin.optix ? twin.optix.get() : twin.cpu.get();
    kernel::osl::Group group;
    if (shape != nullptr) {
        const bool closures = shape->origin() && shape->origin()->description.closures;
        const bool displaces = shape->origin() && shape->origin()->description.displaces;
        const std::size_t named = shape->floats().size() - (closures ? 1U : 0U) - (displaces ? 1U : 0U);
        group.inputs = static_cast<std::uint32_t>(integerInputs_.size());
        group.inputCount = shape->inputs();
        integerInputs_.insert(integerInputs_.end(), shape->integerInputs().begin(), shape->integerInputs().end());
        integerInputs_.resize(group.inputs + group.inputCount, 0U);
        group.outputs = static_cast<std::uint32_t>(outputs_.size());
        group.outputCount = static_cast<std::uint32_t>(named);
        for (std::size_t i = 0; i < named; ++i) {
            const std::uint32_t integer = i < shape->integers().size() ? shape->integers()[i] : 0U;
            outputs_.push_back(kernel::osl::Groups::Output { .floats = shape->floats()[i], .integer = integer });
        }
        group.closures = closures ? 1U : 0U;
        // the host dices the surface a displacement moves, and runs its group there
        if (displaces) {
            groups_.push_back(group);
            return;
        }
    }
    if (!twin.optix) {
        unrun_.push_back(Unrun { .group = number, .why = twin.why });
        groups_.push_back(group);
        return;
    }
    std::expected<Program, v3d::type::Failure> program = twin.optix->program();
    if (!program) {
        unrun_.push_back(Unrun { .group = number, .why = program.error().reason });
        groups_.push_back(group);
        return;
    }
    group.groupdata = program->groupdata;
    if (program->groupdata > kernel::osl::kGroupDataBytes) {
        unrun_.push_back(Unrun { .group = number,
            .why = "its group data takes " + std::to_string(program->groupdata) + " bytes, past the " + std::to_string(kernel::osl::kGroupDataBytes) +
                " a GPU holds on a callable's stack" });
        groups_.push_back(group);
        return;
    }
    group.callable = kernel::osl::kFirstGroupCallable + static_cast<std::uint32_t>(programs_.size());
    programs_.push_back(std::move(*program));
    groups_.push_back(group);
}

};  // namespace v3d::moya::osl
