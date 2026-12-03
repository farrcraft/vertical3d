/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/HipWork.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/hip/Counted.h>
#include <moya/libmoya/device/hip/stages/PathArrays.h>
#include <moya/libmoya/device/hip/stages/Wave.h>
#include <moya/libmoya/device/hip/Textures.h>
#include <moya/libmoya/device/hip/Traversal.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/HipTextures.h>
#include <moya/libmoya/device/gpu/HipTraversal.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/Trace.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/view/HitView.h>
#include <moya/libmoya/texture/Textures.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** The most paths a wave holds. **/
constexpr std::uint32_t kMostPaths = 1U << 18U;

/** The share of the GPU's free memory a wave's paths may take, as a divisor. **/
constexpr std::size_t kMemoryShare = 4;

/**
 * The stages a step runs after the surface stage, in order, each with the count of the list it
 * runs: the leave stage, then the shadow rays.
 **/
constexpr std::array<std::pair<const char *, std::uint32_t>, 2> kAfterSurface { { { "moya_leave_scene", hip::stages::kLeaveList },
{ "moya_shadow", hip::stages::kShadowCount } } };

/** The prefix of every stage kernel's name, and the suffix of each one's counted twin. **/
constexpr std::string_view kPrefix = "moya_";
constexpr std::string_view kCounted = "_counted";

/**
 * The bytes one path of a wave takes. They are its state and a shadow ray, its place in each list
 * and in the list to generate again, its missed flag, its bucket, and a slot of so many floats.
 **/
std::size_t perPath(std::uint32_t floats) {
    return hip::stages::PathArrays::bytes(1) + sizeof(kernel::integrate::shadow::State) + ((hip::stages::kLists + 3U) * sizeof(std::uint32_t)) +
        (std::size_t { floats } * sizeof(float));
}

/** Whether a pass's paths record anything in the film's channels, which they keep in slots. **/
bool keeps(const kernel::integrate::PathInputs & inputs) {
    return inputs.firstHits.size != 0U || inputs.features.size != 0U || !inputs.expressions.none();
}

/** The HIP device's own traversal, which is the only kind its work is given. **/
const HipTraversal & ownOf(const Traversal & traversal) {
    return static_cast<const HipTraversal &>(traversal);
}

};  // namespace

HipWork::HipWork(HipDevice & device) : device_(device) {
}

std::expected<void, v3d::type::Failure> HipWork::ready() {
    return {};
}

void HipWork::reserve(std::uint32_t samples, std::uint32_t floats) {
    if (wave_.capacity < samples) {
        made(samples, floats);
    }
    const std::size_t bytes = std::size_t { wave_.capacity } * floats * sizeof(float);
    if (bytes != 0U && (!slots_ || slots_->bytes() < bytes)) {
        slots_.reset();
        slots_ = device_.allocate(bytes);
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the samples, then the floats of a slot
void HipWork::made(std::uint32_t samples, std::uint32_t floats) {
    const std::size_t fits = device_.available() / kMemoryShare / perPath(floats);
    const auto capacity = static_cast<std::uint32_t>(std::max<std::size_t>(samples, std::min<std::size_t>(kMostPaths, fits)));
    states_ = device_.allocate(hip::stages::PathArrays::bytes(capacity));
    shadows_ = device_.allocate(sizeof(kernel::integrate::shadow::State) * capacity);
    lists_ = device_.allocate(std::size_t { hip::stages::kLists } * capacity * sizeof(std::uint32_t));
    counts_ = device_.allocate(hip::stages::kCounts * sizeof(std::uint32_t));
    missed_ = device_.allocate(capacity * sizeof(std::uint32_t));
    again_ = device_.allocate(capacity * sizeof(std::uint32_t));
    keys_ = device_.allocate(capacity * sizeof(std::uint32_t));
    wave_ = hip::stages::Wave { .live = wave_.live,
        .states = hip::stages::PathArrays::laidOut(states_->address(), capacity),
        .shadows = view<kernel::integrate::shadow::State>(*shadows_),
        .lists = view<std::uint32_t>(*lists_),
        .counts = view<std::uint32_t>(*counts_),
        .missed = view<std::uint32_t>(*missed_),
        .again = view<std::uint32_t>(*again_),
        .keys = view<std::uint32_t>(*keys_),
        .capacity = capacity };
}

void HipWork::sorts(hip::stages::Wave & wave, std::uint32_t materials) {
    wave.buckets = {};
    wave.offsets = {};
    wave.materials = materials;
    wave.shading = hip::stages::kSurfaceList;
    if (!device_.sorting() || materials < HipDevice::kLeastSorted) {
        return;
    }
    const std::uint32_t buckets = materials + 1U;
    const std::size_t bytes = std::size_t { buckets } * sizeof(std::uint32_t);
    if (!buckets_ || buckets_->bytes() < bytes) {
        buckets_.reset();
        offsets_.reset();
        buckets_ = device_.allocate(bytes);
        offsets_ = device_.allocate(bytes);
    }
    // the counts start cleared, and the sum clears them again each time it reads them
    const std::vector<std::uint32_t> none(buckets, 0U);
    device_.upload(*buckets_, none.data(), bytes);
    wave.buckets = kernel::Array<std::uint32_t> { .data = view<std::uint32_t>(*buckets_).data, .size = buckets };
    wave.offsets = kernel::Array<std::uint32_t> { .data = view<std::uint32_t>(*offsets_).data, .size = buckets };
    wave.shading = hip::stages::kSortedList;
}

template <typename Params>
void HipWork::run(const char * kernel, std::uint32_t items, Params & params) {
    if (items == 0U) {
        return;
    }
    params.count = items;
    const glm::uvec2 grid { std::min(items, hip::stages::kListRow), (items + hip::stages::kListRow - 1U) / hip::stages::kListRow };
    if (!counting_) {
        device_.launch(device_.kernels(), kernel, grid, params);
        return;
    }
    const std::string name(kernel);
    const auto start = std::chrono::steady_clock::now();
    device_.launch(device_.kernels(), (name + std::string(kCounted)).c_str(), grid, params);
    stages_[name.substr(kPrefix.size())] += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

bool HipWork::paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
    const std::function<bool()> & stop) {
    const HipTraversal & own = ownOf(traversal);
    if (!own.hierarchy()) {
        throw std::logic_error("the HIP device integrates only through HIP RT's hierarchies");
    }
    if (size.x * size.y == 0U || inputs.count == 0U) {
        return true;
    }
    const std::uint32_t floats = keeps(inputs) ? inputs.pixels.stride : 0U;
    reserve(inputs.count, floats);
    const std::uint32_t pixels = live(size.x * size.y, inputs.pixels);
    const std::optional<kernel::film::Pixels> slots =
        floats != 0U ? std::optional(kernel::film::Pixels { .values = view<float>(*slots_), .width = wave_.capacity, .stride = floats }) : std::nullopt;
    if (!counting_) {
        Staged stages { .paths = { inputs, *own.hierarchy(), held(textures) }, .wave = wave_ };
        if (slots) {
            stages.paths.slots = *slots;
        }
        return waves(stages, pixels, stop);
    }
    const std::array<std::uint32_t, 2> none {};
    device_.upload(*rays_, none.data(), sizeof(none));
    Counting stages { .paths = { inputs, hip::Counted { .traversal = *own.hierarchy(), .rays = view<std::uint32_t>(*rays_).data }, held(textures) },
        .wave = wave_ };
    if (slots) {
        stages.paths.slots = *slots;
    }
    const auto start = std::chrono::steady_clock::now();
    const bool ran = waves(stages, pixels, stop);
    passes_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::array<std::uint32_t, 2> rays {};
    device_.download(*rays_, rays.data(), sizeof(rays));
    nearest_ += rays[0];
    any_ += rays[1];
    return ran;
}

template <typename Params>
bool HipWork::waves(Params & stages, std::uint32_t pixels, const std::function<bool()> & stop) {
    const std::uint32_t samples = stages.paths.count;
    run("moya_uncover", stages.paths.covered.size, stages);
    hip::stages::Wave & wave = stages.wave;
    sorts(wave, stages.paths.surfaces.materials.size);
    const std::uint32_t perWave = wave.capacity / samples;
    for (std::uint32_t first = 0; first < pixels; first += perWave) {
        if (stop && stop()) {
            return false;
        }
        wave.first = first;
        wave.pixels = std::min(perWave, pixels - first);
        wave.intersecting = 0U;
        const std::uint32_t paths = wave.pixels * samples;
        clear();
        run("moya_generate", paths, stages);
        finish(stages, paths);
        run("moya_accumulate", wave.pixels, stages);
    }
    return true;
}

std::uint32_t HipWork::live(std::uint32_t pixels, const kernel::film::Pixels & film) {
    std::vector<std::uint32_t> stopped(pixels);
    device_.download(film.stopped, stopped.data());
    std::vector<std::uint32_t> listed;
    listed.reserve(pixels);
    for (std::uint32_t pixel = 0; pixel < pixels; ++pixel) {
        if (stopped[pixel] == 0U) {
            listed.push_back(pixel);
        }
    }
    const std::size_t bytes = std::max<std::size_t>(pixels, 1U) * sizeof(std::uint32_t);
    if (!live_ || live_->bytes() < bytes) {
        live_.reset();
        live_ = device_.allocate(bytes);
        listed_.clear();
        device_.upload(*live_, listed.data(), listed.size() * sizeof(std::uint32_t));
    } else if (listed != listed_) {
        device_.upload(*live_, listed.data(), listed.size() * sizeof(std::uint32_t));
    }
    listed_ = std::move(listed);
    wave_.live = view<std::uint32_t>(*live_);
    return static_cast<std::uint32_t>(listed_.size());
}

std::array<std::uint32_t, hip::stages::kCounts> HipWork::counted() const {
    std::array<std::uint32_t, hip::stages::kCounts> out {};
    device_.download(*counts_, out.data(), sizeof(out));
    return out;
}

void HipWork::clear() {
    const std::array<std::uint32_t, hip::stages::kCounts> none {};
    device_.upload(*counts_, none.data(), sizeof(none));
}

void HipWork::empty(std::uint32_t list) {
    const std::uint32_t none = 0U;
    device_.upload(*counts_, list * sizeof(std::uint32_t), &none, sizeof(none));
}

template <typename Params>
std::uint32_t HipWork::steps(Params & stages) {
    hip::stages::Wave & wave = stages.wave;
    std::array<std::uint32_t, hip::stages::kCounts> counts = counted();
    for (; counts[wave.intersecting] != 0U; counts = counted()) {
        run("moya_intersect", counts[wave.intersecting], stages);
        empty(wave.intersecting);
        run("moya_shade_medium", counted()[hip::stages::kMediumList], stages);
        empty(hip::stages::kMediumList);
        const std::uint32_t shaded = counted()[hip::stages::kSurfaceList];
        if (wave.shading == hip::stages::kSortedList && shaded != 0U) {
            run("moya_sort_sum", 1U, stages);
            run("moya_sort", shaded, stages);
        }
        run("moya_shade_surface", shaded, stages);
        empty(hip::stages::kSurfaceList);
        for (const auto & [kernel, list] : kAfterSurface) {
            run(kernel, counted()[list], stages);
            empty(list);
        }
        wave.intersecting = hip::stages::kIntersectLists - 1U - wave.intersecting;
    }
    return counts[hip::stages::kMissedCount];
}

std::vector<std::uint32_t> HipWork::marked(std::uint32_t paths) const {
    std::vector<std::uint32_t> flags(paths);
    device_.download(*missed_, flags.data(), flags.size() * sizeof(std::uint32_t));
    std::vector<std::uint32_t> out;
    for (std::uint32_t index = 0; index < paths; ++index) {
        if (flags[index] != 0U) {
            out.push_back(index);
        }
    }
    return out;
}

template <typename Params>
void HipWork::finish(Params & stages, std::uint32_t paths) {
    std::uint32_t missed = steps(stages);
    std::uint32_t ran = paths;
    std::uint32_t waiting = 0;
    std::uint32_t group = paths;
    std::uint32_t stuck = 0;
    while (missed + waiting != 0U) {
        if (!textures_) {
            throw std::logic_error("a path missed a page of texture where no texture is held");
        }
        // one path alone finishes within as many runs as the pool holds pages, when its pages fit
        // in the pool at once
        stuck = missed == ran ? stuck + 1U : 0U;
        if (stuck > 1U && ran > 1U) {
            group = ran / 2U;
            stuck = 0;
        }
        if (ran == 1U && stuck > textures_->slots() + 1U) {
            throw std::runtime_error("a sample reads more pages of texture than the GPU's pool holds, so the texture memory has to be raised");
        }
        textures_->load();
        stages.paths.textures = textures_->view();
        const std::vector<std::uint32_t> again = marked(paths);
        ran = std::min(group, static_cast<std::uint32_t>(again.size()));
        waiting = static_cast<std::uint32_t>(again.size()) - ran;
        device_.upload(*again_, again.data(), ran * sizeof(std::uint32_t));
        clear();
        run("moya_generate_again", ran, stages);
        missed = steps(stages);
    }
}

hip::Textures HipWork::held(const texture::Textures & textures) {
    const kernel::texture::Catalog catalog = textures.catalog();
    if (catalog.textures.size == 0U) {
        textures_.reset();
        return hip::Textures { .catalog = catalog };
    }
    if (!textures_ || stamp_ != textures.stamp()) {
        textures_.reset();
        textures_.emplace(device_, textures);
        stamp_ = textures.stamp();
    }
    return textures_->view();
}

void HipWork::hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) {
    const HipTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const kernel::view::HitView<hip::Traversal> params { .pixels = inputs.pixels,
            .channels = inputs.channels,
            .camera = inputs.camera,
            .traversal = *own.hierarchy(),
            .surfaces = inputs.surfaces,
            .time = inputs.time };
        device_.launch(device_.kernels(), "moya_hits", size, params);
        return;
    }
    const kernel::view::HitView<kernel::geometry::BruteForce> params { .pixels = inputs.pixels,
        .channels = inputs.channels,
        .camera = inputs.camera,
        .traversal = *own.bruteForce(),
        .surfaces = inputs.surfaces,
        .time = inputs.time };
    device_.launch(device_.kernels(), "moya_hits_brute", size, params);
}

void HipWork::trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) {
    const HipTraversal & own = ownOf(traversal);
    if (own.hierarchy()) {
        const kernel::geometry::TraceRays<hip::Traversal> params { .traversal = *own.hierarchy(),
            .rays = inputs.rays,
            .nearest = inputs.nearest,
            .any = inputs.any,
            .width = inputs.width };
        device_.launch(device_.kernels(), "moya_trace", size, params);
        return;
    }
    const kernel::geometry::TraceRays<kernel::geometry::BruteForce> params { .traversal = *own.bruteForce(),
        .rays = inputs.rays,
        .nearest = inputs.nearest,
        .any = inputs.any,
        .width = inputs.width };
    device_.launch(device_.kernels(), "moya_trace_brute", size, params);
}

void HipWork::resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) {
    device_.launch(device_.kernels(), "moya_resolve", size, inputs);
}

void HipWork::count(glm::uvec2 /*size*/) {
    counting_ = true;
    if (!rays_) {
        rays_ = device_.allocate(2U * sizeof(std::uint32_t));
    }
    nearest_ = 0;
    any_ = 0;
    stages_.clear();
    passes_ = 0.0;
}

std::optional<Work::Counts> HipWork::counts() const {
    if (!counting_) {
        return std::nullopt;
    }
    Counts out { .nearest = nearest_, .any = any_ };
    for (const auto & [name, seconds] : stages_) {
        out.kernels.emplace_back(name, passes_ > 0.0 ? seconds / passes_ : 0.0);
    }
    return out;
}

};  // namespace v3d::moya::device::gpu
