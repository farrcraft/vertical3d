/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/ShadingSystem.h>

#include <api/type/Failure.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Origin.h>
#include <moya/libmoya/osl/library/Description.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Shape.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <ios>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>

namespace v3d::moya::osl {

namespace {

/**
 * The values of each layer of a description as moya_osl's table gives them, pointing into the
 * description. strings holds the pointers to each value's strings, which the values point into.
 **/
void valuesOf(const Description & description, std::vector<std::vector<library::Description::Value>> & values,
    std::vector<std::vector<const char *>> & strings) {
    for (const Description::Layer & layer : description.layers) {
        std::vector<library::Description::Value> & given = values.emplace_back();
        for (const Description::Value & value : layer.values) {
            std::vector<const char *> & texts = strings.emplace_back();
            for (const std::string & text : value.strings) {
                texts.push_back(text.c_str());
            }
            given.push_back(library::Description::Value { .name = value.name.c_str(),
                .type = value.type.c_str(),
                .length = value.length,
                .floats = value.floats.data(),
                .floatCount = value.floats.size(),
                .ints = value.integers.data(),
                .intCount = value.integers.size(),
                .strings = texts.data(),
                .stringCount = texts.size() });
        }
    }
}

};  // namespace

std::expected<ShadingSystem, v3d::type::Failure> ShadingSystem::make(const Library & loaded) {
    const library::Module & module = loaded.module();
    library::internal::Shading * shading = module.create();
    if (shading == nullptr) {
        return v3d::type::fail("OSL could not make a shading system");
    }
    return ShadingSystem(&module, shading);
}

std::expected<ShadingSystem, v3d::type::Failure> ShadingSystem::makeOptix(const Library & loaded) {
    const library::Module & module = loaded.module();
    library::internal::Shading * shading = module.createOptix();
    if (shading == nullptr) {
        return v3d::type::fail("OSL could not make a shading system for OptiX, which OSL built without OptiX cannot");
    }
    return ShadingSystem(&module, shading);
}

std::expected<boost::shared_ptr<ShadingSystem>, v3d::type::Failure> ShadingSystem::installed() {
    static std::mutex guard;  // process-wide: moya_osl is loaded once, and every material's groups share its one shading system
    static boost::weak_ptr<ShadingSystem> shared;  // process-wide: as guard, held only while a group or a caller holds the system
    const std::lock_guard<std::mutex> held(guard);
    if (boost::shared_ptr<ShadingSystem> out = shared.lock()) {
        return out;
    }
    const std::expected<Library, v3d::type::Failure> & library = Library::installed();
    if (!library) {
        return std::unexpected(library.error());
    }
    std::expected<ShadingSystem, v3d::type::Failure> made = make(*library);
    if (!made) {
        return std::unexpected(made.error());
    }
    auto out = boost::make_shared<ShadingSystem>(std::move(*made));
    shared = out;
    return out;
}

std::expected<boost::shared_ptr<const Group>, v3d::type::Failure> ShadingSystem::made(const boost::shared_ptr<ShadingSystem> & system,
    const Description & description, const Shaper & shaper) {
    std::expected<Group, v3d::type::Failure> group = system->group(description, shaper);
    if (!group) {
        return std::unexpected(group.error());
    }
    auto out = boost::make_shared<Group>(std::move(*group));
    out->keep(system);
    return out;
}

ShadingSystem::ShadingSystem(const library::Module * module, library::internal::Shading * shading)
    : module_(module), shading_(shading), loaded_(std::make_unique<Loaded>()) {
}

ShadingSystem::~ShadingSystem() {
    close();
}

ShadingSystem::ShadingSystem(ShadingSystem && other) noexcept
    : module_(std::exchange(other.module_, nullptr)), shading_(std::exchange(other.shading_, nullptr)), loaded_(std::move(other.loaded_)) {
}

ShadingSystem & ShadingSystem::operator=(ShadingSystem && other) noexcept {
    if (this != &other) {
        close();
        module_ = std::exchange(other.module_, nullptr);
        shading_ = std::exchange(other.shading_, nullptr);
        loaded_ = std::move(other.loaded_);
    }
    return *this;
}

void ShadingSystem::close() noexcept {
    if (shading_ == nullptr) {
        return;
    }
    module_->destroy(shading_);
    shading_ = nullptr;
    module_ = nullptr;
}

std::expected<void, v3d::type::Failure> ShadingSystem::load(const std::string & name, const boost::filesystem::path & oso) {
    boost::filesystem::ifstream stream(oso, std::ios::binary);
    if (!stream) {
        return v3d::type::fail(oso.string() + " is not read");
    }
    const std::string text { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    if (const char * why = module_->load(shading_, name.c_str(), text.data(), text.size()); why != nullptr) {
        return v3d::type::fail(oso.string() + " is not loaded: " + why);
    }
    const std::lock_guard<std::mutex> held(loaded_->guard);
    loaded_->sources.insert_or_assign(name, std::pair { name, text });
    return {};
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the shader's name, then its text
std::expected<std::string, v3d::type::Failure> ShadingSystem::loaded(const std::string & name, const std::string & oso) {
    const std::lock_guard<std::mutex> held(loaded_->guard);
    const auto found = loaded_->names.find(oso);
    if (found != loaded_->names.end()) {
        return found->second;
    }
    // a second text of the same shader's name is loaded beside the first, not over it
    std::string as = name + "#" + std::to_string(loaded_->names.size());
    if (const char * why = module_->load(shading_, as.c_str(), oso.data(), oso.size()); why != nullptr) {
        return v3d::type::fail(name + " is not loaded: " + why);
    }
    loaded_->names.emplace(oso, as);
    loaded_->sources.insert_or_assign(as, std::pair { name, oso });
    return as;
}

std::optional<std::pair<std::string, std::string>> ShadingSystem::sourceOf(const std::string & loaded) const {
    const std::lock_guard<std::mutex> held(loaded_->guard);
    const auto found = loaded_->sources.find(loaded);
    if (found == loaded_->sources.end()) {
        return std::nullopt;
    }
    return found->second;
}

boost::shared_ptr<const Origin> ShadingSystem::originOf(const Description & description, std::map<std::string, std::optional<library::Shape>> shapes) const {
    auto out = boost::make_shared<Origin>(Origin { .description = description, .shaders = {}, .shapes = std::move(shapes) });
    for (const Description::Layer & layer : description.layers) {
        std::optional<std::pair<std::string, std::string>> source = sourceOf(layer.shader);
        if (!source) {
            return nullptr;
        }
        out->shaders.push_back(std::move(*source));
    }
    return out;
}

std::expected<boost::shared_ptr<const Group>, v3d::type::Failure> ShadingSystem::again(const boost::shared_ptr<ShadingSystem> & system,
    const Group & group) {
    const boost::shared_ptr<const Origin> & origin = group.origin();
    if (!origin) {
        return v3d::type::fail("the group holds no origin to be made again of");
    }
    Description description = origin->description;
    for (std::size_t i = 0; i < description.layers.size() && i < origin->shaders.size(); ++i) {
        const auto & [name, oso] = origin->shaders[i];
        std::expected<std::string, v3d::type::Failure> loaded = system->loaded(name, oso);
        if (!loaded) {
            return std::unexpected(loaded.error());
        }
        description.layers[i].shader = std::move(*loaded);
    }
    const Shaper shaper = [&origin](const std::string & name) -> std::optional<library::Shape> {
        const auto found = origin->shapes.find(name);
        return found == origin->shapes.end() ? std::nullopt : found->second;
    };
    return made(system, description, shaper);
}

std::expected<std::string, v3d::type::Failure> ShadingSystem::operations() const {
    std::string out;
    const library::Text ptx = [](void * context, const char * text, std::size_t size) noexcept {
        static_cast<std::string *>(context)->assign(text, size);
    };
    if (module_->operations(shading_, &out, ptx) == 0U) {
        return v3d::type::fail("the shading system is not for OptiX, and holds no operations compiled to PTX");
    }
    return out;
}

std::expected<std::string, v3d::type::Failure> ShadingSystem::services() const {
    std::string out;
    const library::Text ptx = [](void * context, const char * text, std::size_t size) noexcept {
        static_cast<std::string *>(context)->assign(text, size);
    };
    if (module_->services(shading_, &out, ptx) == 0U) {
        return v3d::type::fail("the shading system is not for OptiX, or the build has no CUDA back end, and it holds no services compiled to PTX");
    }
    return out;
}

std::expected<Group, v3d::type::Failure> ShadingSystem::group(const std::string & shader, const std::vector<std::string> & outputs) {
    Description one;
    one.layers.push_back(Description::Layer { .shader = shader, .name = "layer", .values = {} });
    for (const std::string & output : outputs) {
        one.outputs.push_back(Description::Output { .layer = 0, .parameter = output });
    }
    std::expected<Group, v3d::type::Failure> made = group(one);
    if (!made) {
        return v3d::type::fail(shader + " makes no group: " + made.error().reason);
    }
    return made;
}

std::expected<Group, v3d::type::Failure> ShadingSystem::group(const Description & description, const Shaper & shaper) {
    // the table's types point into the description, which outlives the call
    std::vector<std::vector<library::Description::Value>> values;
    std::vector<std::vector<const char *>> strings;
    valuesOf(description, values, strings);
    std::vector<library::Description::Layer> layers;
    layers.reserve(description.layers.size());
    for (std::size_t i = 0; i < description.layers.size(); ++i) {
        const Description::Layer & layer = description.layers[i];
        layers.push_back(library::Description::Layer { .shader = layer.shader.c_str(), .name = layer.name.c_str(), .values = values[i].data(), .count = values[i].size() });
    }
    std::vector<library::Description::Link> links;
    links.reserve(description.links.size());
    for (const Description::Link & link : description.links) {
        links.push_back(library::Description::Link { .from = link.from, .output = link.output.c_str(), .to = link.to, .input = link.input.c_str() });
    }
    std::vector<library::Description::Input> inputs;
    inputs.reserve(description.inputs.size());
    std::uint32_t floats = 0;
    std::vector<std::uint32_t> integerInputs;
    for (const Description::Input & input : description.inputs) {
        inputs.push_back(library::Description::Input { .layer = input.layer, .parameter = input.parameter.c_str(), .type = input.type.c_str() });
        floats += floatsOf(input.type);
        integerInputs.insert(integerInputs.end(), floatsOf(input.type), input.type == "int" ? 1U : 0U);
    }
    std::vector<library::Description::Output> outputs;
    outputs.reserve(description.outputs.size());
    for (const Description::Output & output : description.outputs) {
        outputs.push_back(library::Description::Output { .layer = output.layer, .parameter = output.parameter.c_str() });
    }
    const library::Description given { .layers = layers.data(),
        .layerCount = layers.size(),
        .links = links.data(),
        .linkCount = links.size(),
        .inputs = inputs.data(),
        .inputCount = inputs.size(),
        .outputs = outputs.data(),
        .outputCount = outputs.size(),
        .closures = description.closures ? 1U : 0U,
        .displaces = description.displaces ? 1U : 0U };

    /** What making the group gives back through its functions. **/
    struct Told {
        std::string why;
        std::vector<std::string> attributes;
        std::vector<std::string> textures;
        const Shaper * shaper { nullptr };
        std::map<std::string, std::optional<library::Shape>> shapes;
    } told;
    told.shaper = &shaper;
    std::vector<std::uint32_t> sizes(outputs.size(), 0U);
    std::vector<std::uint32_t> integers(outputs.size(), 0U);
    library::Making making { .floats = sizes.data(),
        .integers = integers.data(),
        .context = &told,
        .needed = [](void * context, const char * text, std::size_t size) noexcept {
            static_cast<Told *>(context)->attributes.emplace_back(text, size);
        },
        .failed = [](void * context, const char * text, std::size_t size) noexcept {
            static_cast<Told *>(context)->why.assign(text, size);
        },
        .unknown = 0,
        .texture = [](void * context, const char * text, std::size_t size) noexcept {
            static_cast<Told *>(context)->textures.emplace_back(text, size);
        },
        .unknownTextures = 0,
        .shape = [](void * context, const char * name, library::Shape * out) noexcept -> std::uint32_t {
            try {
                Told & asked = *static_cast<Told *>(context);
                const Shaper & shaped = *asked.shaper;
                const std::optional<library::Shape> found = shaped ? shaped(name) : std::nullopt;
                asked.shapes.insert_or_assign(name, found);
                if (!found) {
                    return 0U;
                }
                *out = *found;
                return 1U;
            } catch (const std::exception &) {
                return 0U;
            }
        } };
    library::internal::Group * made = module_->group(shading_, &given, &making);
    if (made == nullptr) {
        return v3d::type::fail(told.why.empty() ? std::string("OSL makes no group") : told.why);
    }
    // a group's closures follow its outputs, as one output more
    sizes.insert(sizes.end(), description.closures ? 1U : 0U, kernel::bsdf::kFlattenedFloats);
    // and a displacement's change to P follows those
    sizes.insert(sizes.end(), description.displaces ? 1U : 0U, 3U);
    integers.resize(sizes.size(), 0U);
    Group out(module_, shading_, made, sizes, floats);
    out.holdsIntegers(std::move(integers), std::move(integerInputs));
    out.madeOf(originOf(description, std::move(told.shapes)));
    out.reads(std::move(told.attributes), making.unknown != 0U);
    out.readsTextures(std::move(told.textures), making.unknownTextures != 0U);
    out.describe(textOf(description));
    out.mayEmit(making.emits != 0U);
    out.mayEnclose(making.encloses != 0U);
    out.maySubsurface(making.subsurfaces != 0U);
    return out;
}

};  // namespace v3d::moya::osl
