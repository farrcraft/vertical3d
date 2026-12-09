/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/internal/Programs.h>

#include <api/type/Failure.h>
#include <moya/libmoya/geometry/Cache.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/kernel/program/Op.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/kernel/volume/openpbr/Interior.h>
#include <moya/libmoya/kernel/volume/openpbr/Subsurface.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::geometry::internal {

namespace {

/**
 * Gives a compiled material the medium it encloses: its volume's, compiled from its volume
 * terminal when it has one. A layered material of no volume terminal takes the medium its
 * transmission gives and the one its subsurface gives, from its surface. Gives back the volume's
 * program, when it compiles. A volume that does not compile is reported, and the material
 * encloses no medium.
 **/
std::optional<material::Compiled> enclose(const scene::Scene & scene, const scene::Handle & handle, material::Compiled & compiled, std::vector<std::string> & names) {
    if (!scene.target(handle, "volume")) {
        if (compiled.material.layered != 0U) {
            compiled.material.surfaceMedia = 1U;
            compiled.material.medium = kernel::volume::openpbr::interior(compiled.material.surface);
            compiled.material.walked = kernel::volume::openpbr::walked(compiled.material.surface);
        }
        return std::nullopt;
    }
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        compiled.reports.push_back("material " + scene.name(handle) + " encloses no medium, because " + library.error().reason);
        return std::nullopt;
    }
    material::Compiled medium = material::compileVolume(*library, scene, handle, names);
    compiled.material.medium = medium.medium;
    compiled.reports.insert(compiled.reports.end(), medium.reports.begin(), medium.reports.end());
    medium.reports.clear();
    return medium;
}

/**
 * Whether a volume's program reads nothing but its fields and constants, so that its medium is
 * bounded where its fields are. Every operation up to Primvar reads only its operands.
 **/
bool boundedBy(const std::vector<kernel::program::Instruction> & instructions) {
    return std::ranges::all_of(instructions, [](const kernel::program::Instruction & instruction) {
        return static_cast<std::uint32_t>(instruction.op) <= static_cast<std::uint32_t>(kernel::program::Op::Primvar) &&
            instruction.op != kernel::program::Op::Image;
    });
}

/**
 * A material's displacement compiled, when its displacement node is a MaterialX, an RI or an OSL
 * node. One that does not compile does not displace, and its report says why. An OSL node at the
 * terminal is never compiled, and its reports say what reading it found. OSL patterns that feed
 * a MaterialX or RI displacement are compiled with it.
 **/
std::optional<material::Compiled> displacementOf(const scene::Scene & scene, const scene::Handle & handle, std::vector<std::string> & names) {
    const std::optional<scene::Handle> displacement = scene.target(handle, "displacement");
    const std::string displacedBy = displacement ? scene.value(*displacement, "language").stringArray().front() : std::string();
    if (displacedBy != "materialx" && displacedBy != "ri" && displacedBy != "osl") {
        return std::nullopt;
    }
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        material::Compiled none;
        none.reports.push_back("material " + scene.name(handle) + " does not displace, because " + library.error().reason);
        return none;
    }
    return material::compileDisplacement(*library, scene, handle, names);
}

/**
 * A material compiled with the medium it encloses, when its surface node is a MaterialX or an RI
 * node, or it has a volume and no surface, which makes it a boundary. A surface that does not
 * compile is diffuse, and its report says why. The volume's program, when it compiles, goes into
 * medium.
 **/
std::optional<material::Compiled> surfaceOf(const scene::Scene & scene, const scene::Handle & handle, std::vector<std::string> & names,
    std::optional<material::Compiled> & medium) {
    const std::optional<scene::Handle> surface = scene.target(handle, "surface");
    if (!surface) {
        if (!scene.target(handle, "volume")) {
            return std::nullopt;
        }
    } else {
        const std::string & language = scene.value(*surface, "language").stringArray().front();
        if (language != "materialx" && language != "ri") {
            return std::nullopt;
        }
    }
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        material::Compiled diffuse;
        diffuse.reports.push_back("material " + scene.name(handle) + " is diffuse, because " + library.error().reason);
        return diffuse;
    }
    material::Compiled out = material::compile(*library, scene, handle, names);
    medium = enclose(scene, handle, out, names);
    return out;
}

/**
 * The reports of a material whose surface node is an OSL node, from reading the nodes of its
 * network, or none for any other material. The surface is not compiled, so the primvars it names
 * are not kept.
 **/
std::vector<std::string> fallbackOf(const scene::Scene & scene, const scene::Handle & handle) {
    const std::optional<scene::Handle> surface = scene.target(handle, "surface");
    if (!surface || scene.value(*surface, "language").stringArray().front() != "osl") {
        return {};
    }
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        return { "material " + scene.name(handle) + " is diffuse, because " + library.error().reason };
    }
    std::vector<std::string> unused;
    return material::compile(*library, scene, handle, unused).reports;
}

/** The scene's shader search path. **/
std::string shaderSearchPathOf(const scene::Scene & scene) {
    return scene::option(scene, "shaderSearchPath").stringArray().front();
}

/**
 * The scene's index of every node of a material's network and of every connection between them:
 * its terminals, and each node that feeds one, directly or through others.
 **/
std::set<std::uint32_t> networkOf(const scene::Scene & scene, const scene::Handle & material, const std::multimap<std::uint32_t, scene::Handle> & feeding) {
    std::set<std::uint32_t> out;
    std::vector<scene::Handle> nodes;
    for (const char * terminal : { "surface", "displacement", "volume" }) {
        if (const std::optional<scene::Handle> node = scene.target(material, terminal)) {
            nodes.push_back(*node);
        }
    }
    while (!nodes.empty()) {
        const scene::Handle node = nodes.back();
        nodes.pop_back();
        if (!out.insert(node.index).second) {
            continue;
        }
        const auto [first, last] = feeding.equal_range(node.index);
        for (auto it = first; it != last; ++it) {
            out.insert(it->second.index);
            if (const std::optional<scene::Handle> from = scene.target(it->second, "from")) {
                nodes.push_back(*from);
            }
        }
    }
    return out;
}

/** Adds each primvar an output's channel reads that no program reads. **/
void channelPrimvarsInto(const scene::Scene & scene, std::vector<std::string> & names) {
    for (const scene::Handle & output : scene.objects("output")) {
        for (const scene::Handle & channel : scene.targets(output, "channels")) {
            const std::string & name = scene.value(channel, "sourceName").stringArray().front();
            if (scene.value(channel, "sourceType").stringArray().front() == "primvar" && !name.empty() && std::ranges::find(names, name) == names.end()) {
                names.push_back(name);
            }
        }
    }
}

/** Every connection of the scene, by the scene's index of the node it feeds. **/
std::multimap<std::uint32_t, scene::Handle> feedingOf(const scene::Scene & scene) {
    std::multimap<std::uint32_t, scene::Handle> out;
    for (const scene::Handle & connection : scene.objects("connection")) {
        if (const std::optional<scene::Handle> to = scene.target(connection, "to")) {
            out.emplace(to->index, connection);
        }
    }
    return out;
}

};  // namespace

Programs::Programs(const scene::Scene & scene, Cache * cache) : names_ { "N", "Cs", "tangent", "st" } {
    std::map<std::uint32_t, Cache::Program> kept;
    std::multimap<std::uint32_t, scene::Handle> feeding;
    if (cache != nullptr) {
        cache->compiled_.clear();
        const std::string searchPath = shaderSearchPathOf(scene);
        if (searchPath != cache->shaderSearchPath_) {
            cache->programs_.clear();
            cache->shaderSearchPath_ = searchPath;
        }
        feeding = feedingOf(scene);
    }
    for (const scene::Handle & handle : scene.objects("material")) {
        Cache::Program program { .handle = handle };
        bool keep = false;
        if (cache != nullptr) {
            program.network = networkOf(scene, handle, feeding);
            keep = keeps(*cache, handle, program.network);
            if (keep) {
                Cache::Program & held = cache->programs_.at(handle.index);
                program.before = std::move(held.before);
                program.after = std::move(held.after);
                program.displacement = std::move(held.displacement);
                program.surface = std::move(held.surface);
                program.volume = std::move(held.volume);
                program.fallback = std::move(held.fallback);
                names_ = program.after;
            }
        }
        if (!keep) {
            program.before = names_;
            program.displacement = displacementOf(scene, handle, names_);
            program.surface = surfaceOf(scene, handle, names_, program.volume);
            program.fallback = fallbackOf(scene, handle);
            program.after = names_;
            if (cache != nullptr) {
                cache->compiled_.insert(handle.index);
            }
        }
        if (program.displacement) {
            displacements_.emplace(handle.index, *program.displacement);
        }
        if (program.surface) {
            compiled_.emplace(handle.index, *program.surface);
        }
        if (program.volume) {
            volumes_.emplace(handle.index, *program.volume);
        }
        if (!program.fallback.empty()) {
            fallbacks_.emplace(handle.index, program.fallback);
        }
        if (cache != nullptr) {
            kept.emplace(handle.index, std::move(program));
        }
    }
    if (cache != nullptr) {
        cache->programs_ = std::move(kept);
        cache->forgotten_.clear();
    }
    channelPrimvarsInto(scene, names_);
}

bool Programs::keeps(const Cache & cache, const scene::Handle & handle, const std::set<std::uint32_t> & network) const {
    const auto held = cache.programs_.find(handle.index);
    if (held == cache.programs_.end() || held->second.handle != handle || held->second.before != names_) {
        return false;
    }
    const auto touched = [&](const std::set<std::uint32_t> & indices) {
        return std::ranges::any_of(indices, [&](std::uint32_t index) { return cache.forgotten_.contains(index); });
    };
    return !cache.forgotten_.contains(handle.index) && !touched(held->second.network) && !touched(network);
}

kernel::surface::Material Programs::place(std::uint32_t material, Prototypes & prototypes, std::vector<std::string> & reports) const {
    const material::Compiled & held = compiled_.at(material);
    reports.insert(reports.end(), held.reports.begin(), held.reports.end());
    kernel::surface::Material out = append(held, prototypes);
    const auto volume = volumes_.find(material);
    if (volume != volumes_.end() && !volume->second.values.empty()) {
        out.mediumProgram = append(volume->second, prototypes).program;
        out.mediumBounded = boundedBy(volume->second.instructions) ? 1U : 0U;
    }
    return out;
}

kernel::surface::Material Programs::append(const material::Compiled & held, Prototypes & prototypes) {
    // the program's instructions and values follow every other material's
    kernel::surface::Material out = held.material;
    const auto values = static_cast<std::uint32_t>(prototypes.programValues.size());
    out.program.instructions = static_cast<std::uint32_t>(prototypes.instructions.size());
    out.program.values = values;
    // an image's number follows every other material's images, and a group's every other group
    const auto images = static_cast<std::uint32_t>(prototypes.images.size());
    const auto groups = static_cast<std::uint32_t>(prototypes.oslGroups.size());
    for (kernel::program::Instruction instruction : held.instructions) {
        if (instruction.op == kernel::program::Op::Image && instruction.in[2] != kernel::texture::kNoTexture) {
            instruction.in[2] += images;
        }
        if (instruction.op == kernel::program::Op::Osl) {
            instruction.in[0] += groups;
        }
        prototypes.instructions.push_back(instruction);
    }
    prototypes.images.insert(prototypes.images.end(), held.images.begin(), held.images.end());
    prototypes.oslGroups.insert(prototypes.oslGroups.end(), held.groups.begin(), held.groups.end());
    prototypes.programValues.insert(prototypes.programValues.end(), held.values.begin(), held.values.end());
    for (const std::uint32_t at : held.colours) {
        prototypes.programColours.push_back(values + at);
    }
    prototypes.programSpaces.insert(prototypes.programSpaces.end(), held.spaces.begin(), held.spaces.end());
    return out;
}

};  // namespace v3d::moya::geometry::internal
