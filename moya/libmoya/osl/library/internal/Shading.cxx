/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shading.h"

#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OSL/shaderglobals.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>
#include <OpenImageIO/ustring.h>

#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/osl/library/internal/Closures.h>
#include <moya/libmoya/osl/library/internal/Group.h>
#include <moya/libmoya/osl/library/internal/Renderer.h>
#include <moya/libmoya/osl/library/Description.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/cuda/Embedded.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v3d::moya::osl::library::internal {

namespace {

/** The floats of a column of a matrix. **/
constexpr int kColumns = 4;

/** The most floats a group's inputs hold together, as many as a material's program holds. **/
constexpr std::size_t kMostInputs = 256;

/** A vector of the shader globals from three floats. **/
OSL::Vec3 vec3(const float * values) {
    return OSL::Vec3 { values[0], values[1], values[2] };
}

/** Whether a transformation mirrors, by the sign of its linear part's determinant. **/
bool mirrors(const float * matrix) {
    const auto at = [&](int column, int row) {
        return matrix[(column * kColumns) + row];
    };
    const float determinant = (at(0, 0) * ((at(1, 1) * at(2, 2)) - (at(2, 1) * at(1, 2)))) - (at(1, 0) * ((at(0, 1) * at(2, 2)) - (at(2, 1) * at(0, 2)))) +
        (at(2, 0) * ((at(0, 1) * at(1, 2)) - (at(1, 1) * at(0, 2))));
    return determinant < 0.0F;
}

};  // namespace

Shading::Shading(bool optix)
    : textures_(OIIO::TextureSystem::create()),
      services_(std::make_unique<Renderer>(textures_.get(), optix)),
      system_(std::make_unique<OSL::ShadingSystem>(services_.get(), textures_.get(), &errors_)),
      optix_(optix) {
    // the JIT fuses no multiply and add, so every instruction set gives the same bits
    system_->attribute("llvm_jit_fma", 0);
    if (optix_) {
        system_->attribute("max_optix_groupdata_alloc", static_cast<int>(kOptixGroupData));
        // each group links moya's services to OSL on the CUDA device in, and inlines them
        const std::span<const unsigned char> services = cuda::bitcode();
        if (!services.empty()) {
            system_->attribute("lib_bitcode", OSL::TypeDesc(OSL::TypeDesc::UINT8, static_cast<int>(services.size())), services.data());
        }
    }
    std::vector<OSL::ustring> names;
    for (const char * name : kRayTypes) {
        names.emplace_back(name);
    }
    system_->attribute("raytypes", OSL::TypeDesc(OSL::TypeDesc::STRING, static_cast<int>(names.size())), names.data());
    Closures::registerAll(*system_);
}

Shading::~Shading() {
    for (const Thread & thread : threads_) {
        system_->release_context(thread.context);
        system_->destroy_thread_info(thread.info);
    }
}

const char * Shading::load(const char * name, const char * oso, std::size_t size) {
    errors_.clear();
    if (system_->LoadMemoryCompiledShader(name, std::string_view(oso, size))) {
        return nullptr;
    }
    failure_ = errors_.text().empty() ? std::string("OSL gives no reason") : errors_.text();
    return failure_.c_str();
}

std::expected<std::unique_ptr<Group>, std::string> Shading::group(const Description & description, Making & making) {
    errors_.clear();
    const std::span<const Description::Layer> layers(description.layers, description.layerCount);
    if (!named(description)) {
        return std::unexpected(std::string("a group of no layers, or one that names a layer it does not have, is not made"));
    }
    auto out = std::make_unique<Group>();
    out->closures = description.closures != 0U;
    out->displaces = description.displaces != 0U;
    // a group for OptiX is named apart from every other, since its name names its direct callable
    out->group = system_->ShaderGroupBegin(optix_ ? "group" + std::to_string(made_++) : std::string(layers.back().name));
    if (!out->group) {
        return std::unexpected(failure(std::string("OSL begins no group for ") + layers.back().name));
    }
    if (std::optional<std::string> why = layered(*out, description)) {
        return std::unexpected(std::move(*why));
    }
    for (const Description::Link & link : std::span<const Description::Link>(description.links, description.linkCount)) {
        if (!system_->ConnectShaders(*out->group, layers[link.from].name, link.output, layers[link.to].name, link.input)) {
            return std::unexpected(failure(std::string(layers[link.from].name) + "'s " + link.output + " does not feed " + layers[link.to].name + "'s " + link.input));
        }
    }
    if (!system_->ShaderGroupEnd(*out->group)) {
        return std::unexpected(failure(std::string("the group of ") + layers.back().name + " is not made"));
    }
    system_->add_symlocs(out->group.get(), placed(*out, description));
    if (std::optional<std::string> why = outputsOf(*out, description, making)) {
        return std::unexpected(std::move(*why));
    }
    if (std::optional<std::string> why = out->closures ? unregistered(*out->group) : std::nullopt) {
        return std::unexpected(std::string("the group of ") + layers.back().name + " " + *why);
    }
    needs(*out->group, making);
    making.emits = out->closures && needsAny(*out->group, { "emission", "uniform_edf" }) ? 1U : 0U;
    making.encloses = out->closures && needsAny(*out->group, { "medium_vdf", "anisotropic_vdf" }) ? 1U : 0U;
    return out;
}

bool Shading::named(const Description & description) {
    const auto within = [&](std::uint32_t layer) {
        return layer < description.layerCount;
    };
    const std::span<const Description::Input> inputs(description.inputs, description.inputCount);
    const std::span<const Description::Output> outputs(description.outputs, description.outputCount);
    const std::span<const Description::Link> links(description.links, description.linkCount);
    return description.layerCount != 0U && std::ranges::all_of(inputs, within, &Description::Input::layer) &&
        std::ranges::all_of(outputs, within, &Description::Output::layer) &&
        std::ranges::all_of(links, [&](const Description::Link & link) { return within(link.from) && within(link.to); });
}

std::string Shading::failure(const std::string & why) const {
    return why + ": " + (errors_.text().empty() ? std::string("OSL gives no reason") : errors_.text());
}

std::optional<std::string> Shading::layered(Group & out, const Description & description) {
    const std::span<const Description::Layer> layers(description.layers, description.layerCount);
    const std::span<const Description::Input> inputs(description.inputs, description.inputCount);
    for (std::size_t layer = 0; layer < layers.size(); ++layer) {
        for (const Description::Value & value : std::span<const Description::Value>(layers[layer].values, layers[layer].count)) {
            if (!parameter(*out.group, value)) {
                return failure(std::string(layers[layer].name) + "'s " + value.name + " is not given");
            }
        }
        for (const Description::Input & input : inputs) {
            const OSL::TypeDesc type(input.type);
            // an input's value varies, so OSL neither folds nor holds it constant
            const std::vector<std::uint8_t> zeros(type.size(), 0U);
            if (input.layer == layer && !system_->Parameter(*out.group, input.parameter, type, zeros.data(), OSL::ParamHints::interpolated)) {
                return failure(std::string(layers[layer].name) + "'s " + input.parameter + " is not an input it reads");
            }
        }
        if (!system_->Shader(*out.group, "surface", layers[layer].shader, layers[layer].name)) {
            return failure(std::string(layers[layer].name) + " is not a layer of the group");
        }
    }
    return std::nullopt;
}

std::vector<OSL::SymLocationDesc> Shading::placed(Group & out, const Description & description) {
    // each input's place in the user data, as its layer and name, and the bytes before it
    std::vector<OSL::SymLocationDesc> placed;
    std::int64_t offset = 0;
    for (const Description::Input & input : std::span<const Description::Input>(description.inputs, description.inputCount)) {
        const OSL::TypeDesc type(input.type);
        placed.emplace_back(std::string(description.layers[input.layer].name) + "." + input.parameter, type, false, OSL::SymArena::UserData, offset);
        offset += static_cast<std::int64_t>(type.size());
        const std::uint8_t integer = type.basetype == OSL::TypeDesc::INT ? 1U : 0U;
        out.integerInputs.insert(out.integerInputs.end(), type.size() / sizeof(float), integer);
    }
    return placed;
}

std::optional<std::string> Shading::outputsOf(Group & out, const Description & description, Making & making) {
    const std::span<const Description::Layer> layers(description.layers, description.layerCount);
    const std::span<const Description::Output> outputs(description.outputs, description.outputCount);
    std::vector<OSL::ustring> names;
    names.reserve(outputs.size());
    for (const Description::Output & output : outputs) {
        names.emplace_back(std::string(layers[output.layer].name) + "." + output.parameter);
    }
    if (!names.empty()) {
        system_->attribute(out.group.get(), "renderer_outputs", OSL::TypeDesc(OSL::TypeDesc::STRING, static_cast<int>(names.size())), names.data());
    }
    {
        // a gettextureinfo() of constant names is answered through making while it is optimised.
        // A group for OptiX is compiled once its outputs are placed.
        const Renderer::Optimising answered(making);
        system_->optimize_group(out.group.get(), nullptr, !optix_);
    }
    for (std::size_t i = 0; i < outputs.size(); ++i) {
        const Description::Output & output = outputs[i];
        const OSL::ShaderSymbol * symbol = system_->find_symbol(*out.group, OSL::ustring(layers[output.layer].name), OSL::ustring(output.parameter));
        const OSL::TypeDesc type = symbol == nullptr ? OSL::TypeDesc() : system_->symbol_typedesc(symbol);
        if (symbol == nullptr || (type.basetype != OSL::TypeDesc::FLOAT && type.basetype != OSL::TypeDesc::INT) || type.arraylen < 0) {
            return std::string(layers[output.layer].name) + " has no output " + output.parameter + " of floats or integers";
        }
        out.symbols.push_back(symbol);
        out.integers.push_back(type.basetype == OSL::TypeDesc::INT ? 1U : 0U);
        out.floats.push_back(static_cast<std::uint32_t>(type.numelements() * type.aggregate));
        making.floats[i] = out.floats.back();
    }
    return optix_ ? compiled(out, description) : std::nullopt;
}

std::optional<std::string> Shading::compiled(Group & out, const Description & description) {
    const std::span<const Description::Layer> layers(description.layers, description.layerCount);
    const std::span<const Description::Output> outputs(description.outputs, description.outputCount);
    std::vector<OSL::SymLocationDesc> placed;
    std::int64_t offset = 0;
    for (std::size_t i = 0; i < outputs.size(); ++i) {
        const OSL::TypeDesc type = system_->symbol_typedesc(out.symbols[i]);
        placed.emplace_back(std::string(layers[outputs[i].layer].name) + "." + outputs[i].parameter, type, false, OSL::SymArena::Outputs, offset);
        offset += static_cast<std::int64_t>(type.size());
    }
    system_->add_symlocs(out.group.get(), placed);
    system_->optimize_group(out.group.get(), nullptr, true);
    OSL::ustring entry;
    int groupdata = 0;
    if (!system_->getattribute(out.group.get(), "ptx_compiled_version", OSL::TypeDesc::PTR, &out.ptx) || out.ptx.empty() ||
        !system_->getattribute(out.group.get(), "group_fused_name", OSL::TypeString, &entry) ||
        !system_->getattribute(out.group.get(), "llvm_groupdata_size", OSL::TypeInt, &groupdata)) {
        return failure(std::string("the group of ") + layers.back().name + " is not compiled to PTX");
    }
    out.entry = entry.string();
    out.groupdata = static_cast<std::uint32_t>(std::max(groupdata, 0));
    return std::nullopt;
}

std::string Shading::operations() const {
    const char * ptx = nullptr;
    int size = 0;
    if (!optix_ || !system_->getattribute("shadeops_cuda_ptx", OSL::TypeDesc::PTR, static_cast<void *>(&ptx)) ||
        !system_->getattribute("shadeops_cuda_ptx_size", OSL::TypeInt, &size) || ptx == nullptr || size <= 0) {
        return {};
    }
    return { ptx, static_cast<std::size_t>(size) };
}

std::string_view Shading::services() const {
    return optix_ ? cuda::ptx() : std::string_view {};
}

std::optional<std::string> Shading::unregistered(OSL::ShaderGroup & group) {
    int count = 0;
    const OSL::ustring * needed = nullptr;
    if (!system_->getattribute(&group, "num_closures_needed", OSL::TypeInt, &count) ||
        !system_->getattribute(&group, "closures_needed", OSL::TypeDesc::PTR, static_cast<void *>(&needed)) || needed == nullptr) {
        return std::nullopt;
    }
    std::string names;
    for (const OSL::ustring & name : std::span<const OSL::ustring>(needed, static_cast<std::size_t>(std::max(count, 0)))) {
        const char * asked = name.c_str();
        if (!system_->query_closure(&asked, nullptr, nullptr)) {
            names += (names.empty() ? "" : ", ") + name.string();
        }
    }
    if (names.empty()) {
        return std::nullopt;
    }
    return "needs closures moya does not render: " + names;
}

bool Shading::needsAny(OSL::ShaderGroup & group, std::initializer_list<std::string_view> names) {
    int count = 0;
    const OSL::ustring * needed = nullptr;
    if (!system_->getattribute(&group, "num_closures_needed", OSL::TypeInt, &count) ||
        !system_->getattribute(&group, "closures_needed", OSL::TypeDesc::PTR, static_cast<void *>(&needed)) || needed == nullptr) {
        return false;
    }
    return std::ranges::any_of(std::span<const OSL::ustring>(needed, static_cast<std::size_t>(std::max(count, 0))),
        [&names](const OSL::ustring & name) { return std::ranges::find(names, name.string()) != names.end(); });
}

bool Shading::parameter(OSL::ShaderGroup & group, const Description::Value & value) {
    OSL::TypeDesc type(value.type);
    if (value.length > 0) {
        type.arraylen = value.length;
    }
    if (type.basetype == OSL::TypeDesc::STRING) {
        std::vector<OSL::ustring> strings;
        for (const char * text : std::span<const char * const>(value.strings, value.stringCount)) {
            strings.emplace_back(text);
        }
        return strings.size() == type.numelements() && system_->Parameter(group, value.name, type, strings.data());
    }
    if (type.basetype == OSL::TypeDesc::INT) {
        return value.intCount == type.numelements() && system_->Parameter(group, value.name, type, value.ints);
    }
    return value.floatCount == type.numelements() * type.aggregate && system_->Parameter(group, value.name, type, value.floats);
}

void Shading::needs(OSL::ShaderGroup & group, Making & making) {
    int count = 0;
    int unknown = 0;
    system_->getattribute(&group, "num_attributes_needed", count);
    system_->getattribute(&group, "unknown_attributes_needed", unknown);
    making.unknown = unknown != 0 ? 1U : 0U;
    textures(group, making);
    const OSL::ustring * names = nullptr;
    const OSL::ustring * scopes = nullptr;
    if (count <= 0 || !system_->getattribute(&group, "attributes_needed", OSL::TypeDesc::PTR, static_cast<void *>(&names)) ||
        !system_->getattribute(&group, "attribute_scopes", OSL::TypeDesc::PTR, static_cast<void *>(&scopes)) || names == nullptr || scopes == nullptr) {
        return;
    }
    const std::span<const OSL::ustring> named(names, static_cast<std::size_t>(count));
    const std::span<const OSL::ustring> scoped(scopes, static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < named.size(); ++i) {
        if (scoped[i].empty()) {
            making.needed(making.context, named[i].c_str(), named[i].size());
        }
    }
}

void Shading::textures(OSL::ShaderGroup & group, Making & making) {
    int count = 0;
    int unknown = 0;
    system_->getattribute(&group, "num_textures_needed", count);
    system_->getattribute(&group, "unknown_textures_needed", unknown);
    making.unknownTextures = unknown != 0 ? 1U : 0U;
    const OSL::ustring * names = nullptr;
    if (count <= 0 || making.texture == nullptr || !system_->getattribute(&group, "textures_needed", OSL::TypeDesc::PTR, static_cast<void *>(&names)) ||
        names == nullptr) {
        return;
    }
    for (const OSL::ustring & name : std::span<const OSL::ustring>(names, static_cast<std::size_t>(count))) {
        making.texture(making.context, name.c_str(), name.size());
    }
}

OSL::ShadingContext & Shading::context() {
    Thread & thread = threads_.local();
    if (thread.context == nullptr) {
        thread.info = system_->create_thread_info();
        thread.context = system_->get_context(thread.info);
    }
    return *thread.context;
}

bool Shading::execute(const Group & group, const Point & point, const Services & services, const float * inputs, std::size_t count, float * out,
    std::size_t size) {
    if (optix_) {
        return false;
    }
    std::size_t needed = 0;
    for (const std::uint32_t floats : group.floats) {
        needed += floats;
    }
    if (group.closures) {
        needed += kernel::bsdf::kFlattenedFloats;
    }
    if (group.displaces) {
        needed += 3U;
    }
    if (needed > size || count != group.integerInputs.size() || count > kMostInputs) {
        return false;
    }
    // the user data the inputs are read from: each float as it is, or the whole number nearest it,
    // held within an int's range, and 0 for a value that is not finite
    constexpr float kMostInteger = 2147483520.0F;
    std::array<std::uint32_t, kMostInputs> data {};
    for (std::size_t i = 0; i < count; ++i) {
        if (group.integerInputs[i] == 0U) {
            data.at(i) = std::bit_cast<std::uint32_t>(inputs[i]);
            continue;
        }
        const float held = std::isfinite(inputs[i]) ? std::clamp(inputs[i], -kMostInteger, kMostInteger) : 0.0F;
        data.at(i) = std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(held)));  // checked: finite, and held within an int's range
    }
    Renderer::State state { .point = &point, .services = &services };
    OSL::ShaderGlobals sg {};
    sg.P = vec3(point.position);
    sg.dPdx = vec3(point.dPdx);
    sg.dPdy = vec3(point.dPdy);
    sg.I = vec3(point.incident);
    sg.N = vec3(point.normal);
    sg.Ng = vec3(point.geometric);
    sg.u = point.u;
    sg.dudx = point.dudx;
    sg.dudy = point.dudy;
    sg.v = point.v;
    sg.dvdx = point.dvdx;
    sg.dvdy = point.dvdy;
    sg.dPdu = vec3(point.dPdu);
    sg.dPdv = vec3(point.dPdv);
    sg.time = point.time;
    sg.renderstate = &state;
    sg.object2common = static_cast<OSL::TransformationPtr>(point.toWorld);
    sg.shader2common = sg.object2common;
    sg.raytype = static_cast<int>(point.rayType);
    sg.flipHandedness = mirrors(point.toWorld) ? 1 : 0;
    sg.backfacing = point.backfacing != 0U ? 1 : 0;

    OSL::ShadingContext & running = context();
    if (!system_->execute(running, *group.group, 0, 0, sg, data.data(), nullptr)) {
        return false;
    }
    for (std::size_t i = 0; i < group.symbols.size(); ++i) {
        const void * at = system_->symbol_address(running, group.symbols[i]);
        const std::uint32_t floats = group.floats[i];
        if (at == nullptr) {
            std::memset(out, 0, floats * sizeof(float));
        } else if (group.integers[i] != 0U) {
            const auto * integers = static_cast<const int *>(at);
            for (std::uint32_t j = 0; j < floats; ++j) {
                out[j] = static_cast<float>(integers[j]);
            }
        } else {
            std::memcpy(out, at, floats * sizeof(float));
        }
        out = std::next(out, floats);
    }
    if (group.closures) {
        Closures::flatten(sg.Ci, out, std::span<const char * const>(services.labels, services.labelCount));
        out = std::next(out, kernel::bsdf::kFlattenedFloats);
    }
    if (group.displaces) {
        out[0] = sg.P.x - point.position[0];
        out[1] = sg.P.y - point.position[1];
        out[2] = sg.P.z - point.position[2];
    }
    return true;
}

};  // namespace v3d::moya::osl::library::internal
