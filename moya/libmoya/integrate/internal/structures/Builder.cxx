/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/integrate/internal/structures/Builder.h>

#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuTextures.h>
#include <moya/libmoya/device/CpuTraversal.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/internal/structures/Source.h>
#include <moya/libmoya/kernel/program/Op.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/lpe/Expression.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/GpuGroups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Groups.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/libmoya/volume/Volumes.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::integrate::internal::structures {

namespace {

/** What a render throws when it reads a structure it has not built. **/
constexpr const char * kUnbuilt = "a render session read a structure before it built one";

/** The box that bounds the world over the shutter. **/
accel::Box whole(const accel::LinearBox & bounds) {
    accel::Box out = bounds.start;
    out.grow(bounds.end);
    return out;
}

/** The radius of a sphere about the box that bounds the world over the shutter, or zero. **/
float reach(const accel::LinearBox & bounds) {
    const accel::Box all = whole(bounds);
    return all.empty() ? 0.0F : 0.5F * glm::length(all.upper - all.lower);
}

/** The pixel filter the scene's options name, of the width they give. **/
void filterInto(std::optional<film::Filter> & out, device::Device & device, const scene::Scene & scene) {
    rib::Filter kind = rib::Filter::Gaussian;
    rib::filterNamed(scene::option(scene, "filter").stringArray().front(), &kind);
    const std::vector<float> width = scene::option(scene, "filterWidth").floatArray();
    out.reset();
    out.emplace(device, kind, glm::vec2 { width[0], width[1] });
}

/** Adds the number of each group of OSL shaders a program of the prototypes' runs. **/
void groupsRun(const geometry::Prototypes & made, const kernel::program::Program & program, std::set<std::uint32_t> & out) {
    const std::size_t first = program.instructions;
    const std::size_t last = std::min(first + program.count, made.instructions.size());
    for (std::size_t i = first; i < last; ++i) {
        if (made.instructions[i].op == kernel::program::Op::Osl) {
            out.insert(made.instructions[i].in[0]);
        }
    }
}

/**
 * The groups of OSL shaders a material runs: its surface's, when the surface is an OSL node, and
 * each its program or its medium's program runs.
 **/
std::set<std::uint32_t> groupsOfMaterial(const geometry::Prototypes & made, const kernel::surface::Material & material) {
    std::set<std::uint32_t> out;
    if (material.closured != 0U) {
        out.insert(material.closureGroup);
    }
    groupsRun(made, material.program, out);
    groupsRun(made, material.mediumProgram, out);
    return out;
}

/** The name of a material of the prototypes, or its index where they hold no handle of it. **/
std::string materialName(const scene::Scene & scene, const geometry::Prototypes & made, std::size_t index) {
    const bool named = index < made.materialHandles.size() && scene.contains(made.materialHandles[index]);
    return named ? scene.name(made.materialHandles[index]) : std::to_string(index);
}


/** A structure as the last build left it, or std::logic_error before the first. **/
template <typename T>
const T & built(const std::optional<T> & structure) {
    if (!structure) {
        throw std::logic_error(kUnbuilt);
    }
    return *structure;
}

};  // namespace

Builder::Builder(device::Device & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger, std::unique_ptr<Source> source) :
    device_(device), config_(config), logger_(logger), source_(std::move(source)), tables_(device) {
}

void Builder::build(const scene::Scene & scene, bool built, std::uint64_t version, Built & record, const std::function<double()> & lap) {
    // the groups read the surfaces and the traversal, which may be made again below
    groups_.reset();
    hostGroups_.reset();
    if (gpuGroups_) {
        gpuGroups_->release();
    }
    source_->update(scene);
    const geometry::Prototypes & made = source_->prototypes();
    const accel::Assembly & assembly = source_->assembly();
    // the traversal before is kept until the next is built, which may keep parts of it
    std::optional<view::Tracing> earlier = std::exchange(tracing_, std::nullopt);
    if (earlier) {
        tracing_.emplace(device_, made, assembly, device::Earlier { .traversal = &earlier->traversal(), .rebuilt = source_->rebuiltGeometries() });
    } else {
        tracing_.emplace(device_, made, assembly);
    }
    earlier.reset();
    record.geometry = lap();
    // the surfaces are made from the prototypes alone, so a version whose edits touched only
    // cameras, and gathered no geometry, group or material anew, keeps them
    const std::vector<scene::Change> changed = built ? scene.changes(version) : std::vector<scene::Change> {};
    const auto only = [&](const char * kind) {
        const std::optional<std::uint32_t> index = scene.schema().find(kind);
        return built && index && std::all_of(changed.begin(), changed.end(), [&](const scene::Change & each) { return each.handle.kind == *index; });
    };
    record.madeSurfaces = !surfaces_ || !source_->keepsSurfaces(only("camera"));
    if (record.madeSurfaces) {
        surfaces_.reset();
        surfaces_.emplace(device_, made, config_);
        for (const std::string & note : surfaces_->notes()) {
            if (logger_) {
                logger_->get()->warn("{}", note);
            }
        }
    }
    record.surfaces = lap();
    if (volumes_) {
        volumes_->update(device_, made);
    } else {
        volumes_.emplace(device_, made);
    }
    hostCopies(made, record.madeSurfaces);
    record.volumes = lap();
    const texture::Options options = texture::optionsOf(scene);
    if (textures_ && textures_->options() == options) {
        textures_->update(device_, made.images);
    } else {
        textures_.reset();
        textures_.emplace(device_, made.images, options, config_, logger_);
    }
    // a shader's texture() reads the textures, so the groups are made after them
    groupsOf(scene, made, record);
    record.textures = lap();
    // a device that is its own host shades lights through its own groups, and any other through
    // the host's copy of those the device runs
    const std::optional<osl::Groups> & lighting = groups_ ? groups_ : hostGroups_;
    const light::Shading shading { .surfaces = (hostSurfaces_ ? *hostSurfaces_ : *surfaces_).view(),
        .textures = device::cpuTextures(*textures_, lighting ? &*lighting : nullptr),
        .volumes = (hostVolumes_ ? *hostVolumes_ : *volumes_).view() };
    if (!lights_) {
        lights_.emplace(device_, config_, logger_);
    }
    lights_->update(scene, made, shading, reach(assembly.bounds));
    labelled(scene, lights_->labels());
    record.lights = lap();
    // the pixel filter is made from the options alone
    const std::optional<std::uint32_t> optionsKind = scene.schema().find("options");
    record.madeFilter = !filter_ || !built || !optionsKind ||
        std::any_of(changed.begin(), changed.end(), [&](const scene::Change & each) { return each.handle.kind == *optionsKind; });
    if (record.madeFilter) {
        filterInto(filter_, device_, scene);
    }
    record.filter = lap();
}

void Builder::groupsOf(const scene::Scene & scene, const geometry::Prototypes & made, Built & record) {
    groups_.reset();
    hostGroups_.reset();
    record.withoutOsl.clear();
    device::CpuDevice & host = device_.host();
    if (static_cast<device::Device *>(&host) != &device_) {
        without(scene, made, gpuGroupsOf(scene, made), record);
        hostGroupsOf(scene, made);
        return;
    }
    if (made.oslGroups.empty() || !tracing_ || !surfaces_) {
        return;
    }
    // a device that is its own host is a CPU, whose traversal is the CPU's
    const auto & traversal = static_cast<const device::CpuTraversal &>(tracing_->traversal());
    groups_.emplace(made.oslGroups, scene, surfaces_->view(), made.primvarNames, traversal.nearest(host), &*textures_, made.images);
}

std::expected<std::vector<osl::Callables::Unrun>, std::string> Builder::gpuGroupsOf(const scene::Scene & scene, const geometry::Prototypes & made) {
    // a CUDA GPU runs OSL through OptiX, and every other GPU gives each group's defaults
    auto * cuda = dynamic_cast<device::gpu::CudaDevice *>(&device_);
    if (cuda == nullptr) {
        return std::unexpected("the device runs no OSL");
    }
    if (!gpuGroups_) {
        if (made.oslGroups.empty()) {
            return {};
        }
        const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
        if (!library) {
            return std::unexpected("the device cannot run OSL: " + library.error().reason);
        }
        std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::makeOptix(*library);
        if (!system) {
            return std::unexpected("the device cannot run OSL: " + system.error().reason);
        }
        gpuGroups_.emplace(device_, *library, boost::make_shared<osl::ShadingSystem>(std::move(*system)),
            [cuda](const device::cuda::CallablesInput & input) { return cuda->callables(input); });
    }
    if (!surfaces_) {
        return std::unexpected(std::string(kUnbuilt));
    }
    const std::expected<void, v3d::type::Failure> built = gpuGroups_->build(made.oslGroups, scene, surfaces_->view(), made.primvarNames, &*textures_, made.images);
    if (!built) {
        return std::unexpected("the device runs none of the scene's OSL: " + built.error().reason);
    }
    return gpuGroups_->unrun();
}

void Builder::hostGroupsOf(const scene::Scene & scene, const geometry::Prototypes & made) {
    std::vector<boost::shared_ptr<const osl::Group>> runs = gpuGroups_ ? gpuGroups_->runs() : std::vector<boost::shared_ptr<const osl::Group>> {};
    const auto present = [](const boost::shared_ptr<const osl::Group> & each) { return each != nullptr; };
    if (!hostSurfaces_ || std::ranges::none_of(runs, present)) {
        return;
    }
    // a trace meets nothing here, as it meets nothing on the GPU
    hostGroups_.emplace(std::move(runs), scene, hostSurfaces_->view(), made.primvarNames, osl::Tracer(), &*textures_, made.images);
}

void Builder::without(const scene::Scene & scene, const geometry::Prototypes & made, const std::expected<std::vector<osl::Callables::Unrun>, std::string> & unrun,
    Built & record) {
    for (std::size_t i = 0; i < made.materials.size(); ++i) {
        const std::set<std::uint32_t> runs = groupsOfMaterial(made, made.materials[i]);
        std::string why;
        if (!unrun) {
            why = runs.empty() ? std::string() : unrun.error();
        } else {
            const auto found = std::ranges::find_if(*unrun, [&](const osl::Callables::Unrun & each) { return runs.contains(each.group); });
            if (found != unrun->end()) {
                why = "the device does not run its group " + std::to_string(found->group) + ": " + found->why;
            }
        }
        if (why.empty()) {
            continue;
        }
        const std::string name = materialName(scene, made, i);
        record.withoutOsl.push_back(name);
        if (warnedOsl_.insert(name).second && logger_) {
            logger_->get()->warn("material {} renders without its OSL, because {}", name, why);
        }
    }
}

void Builder::labelled(const scene::Scene & scene, const std::vector<std::string> & groups) {
    std::vector<std::string> expressions;
    for (const channel::Channel & channel : channel::channelsOf(scene)) {
        if (channel.source == channel::Source::Lpe) {
            expressions.push_back(channel.sourceName);
        }
    }
    labels_ = lpe::labelsOf(expressions, groups);
    if (groups_) {
        groups_->label(labels_);
    }
    if (hostGroups_) {
        hostGroups_->label(labels_);
    }
    if (gpuGroups_) {
        gpuGroups_->label(labels_);
    }
}

const osl::Groups * Builder::groups() const {
    return groups_ ? &*groups_ : nullptr;
}

device::Work::OslGroups Builder::oslGroups() const {
    return device::Work::OslGroups { .cpu = groups(), .gpu = gpuGroups_ ? gpuGroups_->groups() : nullptr };
}

void Builder::hostCopies(const geometry::Prototypes & made, bool madeSurfaces) {
    device::CpuDevice & host = device_.host();
    // a device that is its own host reads the structures it rendered with
    if (static_cast<device::Device *>(&host) == &device_) {
        hostSurfaces_.reset();
        hostVolumes_.reset();
        return;
    }
    if (madeSurfaces || !hostSurfaces_) {
        hostSurfaces_.reset();
        hostSurfaces_.emplace(host, made, config_);
    }
    if (hostVolumes_) {
        hostVolumes_->update(host, made);
    } else {
        hostVolumes_.emplace(host, made);
    }
}

void Builder::counted(Built & record) const {
    source_->into(record);
    record.madeLights = lights().madeLights().size();
    record.tree = lights().builtTree();
    record.laidOut = volumes().laidOut();
}

const view::Tracing & Builder::tracing() const {
    return built(tracing_);
}

const geometry::Surfaces & Builder::surfaces() const {
    return built(surfaces_);
}

const volume::Volumes & Builder::volumes() const {
    return built(volumes_);
}

const texture::Textures & Builder::textures() const {
    return built(textures_);
}

const light::Lights & Builder::lights() const {
    return built(lights_);
}

accel::Box Builder::bounds() const {
    if (!tracing_) {
        throw std::logic_error(kUnbuilt);
    }
    return whole(source_->assembly().bounds);
}

const std::vector<std::string> & Builder::labels() const {
    if (!lights_) {
        throw std::logic_error(kUnbuilt);
    }
    return labels_;
}

const film::Filter & Builder::filter() const {
    return built(filter_);
}

};  // namespace v3d::moya::integrate::internal::structures
