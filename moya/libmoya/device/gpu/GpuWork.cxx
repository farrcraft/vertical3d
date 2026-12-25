/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/GpuWork.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/GpuTextures.h>
#include <moya/libmoya/device/gpu/stages/PathArrays.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/device/gpu/stages/Wave.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/guide/Vertices.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/integrate/shadow/State.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Pages.h>
#include <moya/libmoya/texture/Textures.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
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
constexpr std::array<std::pair<const char *, std::uint32_t>, 2> kAfterSurface { { { "moya_leave_scene", stages::kLeaveList },
{ "moya_shadow", stages::kShadowCount } } };

/** The prefix of every stage's entry, and the suffix of each one's counted twin. **/
constexpr std::string_view kPrefix = "moya_";
constexpr std::string_view kCounted = "_counted";

/**
 * The bytes one path of a wave takes. They are its state and a shadow ray, its place in each list
 * and in the list to generate again, its missed flag, its bucket, and a slot of so many floats.
 * While the field trains, they are also the points it keeps, and its shadow ray's count of them.
 **/
std::size_t perPath(std::uint32_t floats, bool trains) {
    const std::size_t guiding = trains ? sizeof(kernel::guide::Vertices) + sizeof(std::uint32_t) : 0U;
    return stages::PathArrays::bytes(1) + sizeof(kernel::integrate::shadow::State) + ((stages::kLists + 3U) * sizeof(std::uint32_t)) +
        (std::size_t { floats } * sizeof(float)) + guiding;
}

/** Whether a pass's paths record anything in the film's channels, which they keep in slots. **/
bool keeps(const kernel::integrate::PathInputs & inputs) {
    return inputs.firstHits.size != 0U || inputs.features.size != 0U || !inputs.expressions.none();
}

};  // namespace

GpuWork::GpuWork(GpuDevice & device) : device_(device) {
}

std::expected<void, v3d::type::Failure> GpuWork::ready() {
    return {};
}

bool GpuWork::counting() const {
    return counting_;
}

std::uint32_t * GpuWork::rays() const {
    return rays_ ? view<std::uint32_t>(*rays_).data : nullptr;
}

void GpuWork::reserve(std::uint32_t samples, std::uint32_t floats, bool trains) {
    if (wave_.capacity < samples || (trains && !vertices_)) {
        made(samples, floats, trains);
    }
    wave_.vertices = trains ? view<kernel::guide::Vertices>(*vertices_) : kernel::Array<kernel::guide::Vertices> {};
    wave_.kept = trains ? view<std::uint32_t>(*kept_) : kernel::Array<std::uint32_t> {};
    const std::size_t bytes = std::size_t { wave_.capacity } * floats * sizeof(float);
    if (bytes != 0U && (!slotBuffer_ || slotBuffer_->bytes() < bytes)) {
        slotBuffer_.reset();
        slotBuffer_ = device_.allocate(bytes);
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the samples, then the floats of a slot
void GpuWork::made(std::uint32_t samples, std::uint32_t floats, bool trains) {
    const std::size_t fits = device_.available() / kMemoryShare / perPath(floats, trains);
    const auto capacity = static_cast<std::uint32_t>(std::max<std::size_t>(samples, std::min<std::size_t>(kMostPaths, fits)));
    states_ = device_.allocate(stages::PathArrays::bytes(capacity));
    shadows_ = device_.allocate(sizeof(kernel::integrate::shadow::State) * capacity);
    lists_ = device_.allocate(std::size_t { stages::kLists } * capacity * sizeof(std::uint32_t));
    counts_ = device_.allocate(stages::kCounts * sizeof(std::uint32_t));
    missed_ = device_.allocate(capacity * sizeof(std::uint32_t));
    again_ = device_.allocate(capacity * sizeof(std::uint32_t));
    keys_ = device_.allocate(capacity * sizeof(std::uint32_t));
    vertices_.reset();
    kept_.reset();
    if (trains) {
        vertices_ = device_.allocate(capacity * sizeof(kernel::guide::Vertices));
        kept_ = device_.allocate(capacity * sizeof(std::uint32_t));
    }
    wave_ = stages::Wave { .live = wave_.live,
        .states = stages::PathArrays::laidOut(states_->address(), capacity),
        .shadows = view<kernel::integrate::shadow::State>(*shadows_),
        .lists = view<std::uint32_t>(*lists_),
        .counts = view<std::uint32_t>(*counts_),
        .missed = view<std::uint32_t>(*missed_),
        .again = view<std::uint32_t>(*again_),
        .keys = view<std::uint32_t>(*keys_),
        .capacity = capacity };
}

void GpuWork::sorts(std::uint32_t materials) {
    wave_.buckets = {};
    wave_.offsets = {};
    wave_.materials = materials;
    wave_.shading = stages::kSurfaceList;
    if (!device_.sorting() || materials < GpuDevice::kLeastSorted) {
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
    wave_.buckets = kernel::Array<std::uint32_t> { .data = view<std::uint32_t>(*buckets_).data, .size = buckets };
    wave_.offsets = kernel::Array<std::uint32_t> { .data = view<std::uint32_t>(*offsets_).data, .size = buckets };
    wave_.shading = stages::kSortedList;
}

void GpuWork::run(const char * entry, std::uint32_t items) {
    if (items == 0U) {
        return;
    }
    const glm::uvec2 grid { std::min(items, stages::kListRow), (items + stages::kListRow - 1U) / stages::kListRow };
    if (!counting_) {
        launch(entry, grid, items);
        return;
    }
    const std::string name(entry);
    const auto start = std::chrono::steady_clock::now();
    launch((name + std::string(kCounted)).c_str(), grid, items);
    stages_[name.substr(kPrefix.size())] += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

bool GpuWork::paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
    const OslGroups & groups, const std::function<bool()> & stop) {
    tracing(traversal);
    if (size.x * size.y == 0U || inputs.count == 0U) {
        return true;
    }
    const std::uint32_t floats = keeps(inputs) ? inputs.pixels.stride : 0U;
    reserve(inputs.count, floats, inputs.guide.trains());
    const std::uint32_t pixels = live(size.x * size.y, inputs.pixels);
    slots_ = floats != 0U ? std::optional(kernel::film::Pixels { .values = view<float>(*slotBuffer_), .width = wave_.capacity, .stride = floats })
                          : std::nullopt;
    inputs_ = &inputs;
    access_ = held(textures);
    access_.groups = groups.gpu;
    if (!counting_) {
        const bool ran = waves(pixels, stop);
        inputs_ = nullptr;
        return ran;
    }
    const std::array<std::uint32_t, 2> none {};
    device_.upload(*rays_, none.data(), sizeof(none));
    const auto start = std::chrono::steady_clock::now();
    const bool ran = waves(pixels, stop);
    inputs_ = nullptr;
    passes_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::array<std::uint32_t, 2> rays {};
    device_.download(*rays_, rays.data(), sizeof(rays));
    nearest_ += rays[0];
    any_ += rays[1];
    return ran;
}

bool GpuWork::waves(std::uint32_t pixels, const std::function<bool()> & stop) {
    const std::uint32_t samples = inputs_->count;
    run("moya_uncover", inputs_->covered.size);
    sorts(inputs_->surfaces.materials.size);
    const std::uint32_t perWave = wave_.capacity / samples;
    for (std::uint32_t first = 0; first < pixels; first += perWave) {
        if (stop && stop()) {
            return false;
        }
        wave_.first = first;
        wave_.pixels = std::min(perWave, pixels - first);
        wave_.intersecting = 0U;
        const std::uint32_t paths = wave_.pixels * samples;
        clear();
        run("moya_generate", paths);
        finish(paths);
        run("moya_accumulate", wave_.pixels);
    }
    return true;
}

std::uint32_t GpuWork::live(std::uint32_t pixels, const kernel::film::Pixels & film) {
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

std::array<std::uint32_t, stages::kCounts> GpuWork::counted() const {
    std::array<std::uint32_t, stages::kCounts> out {};
    device_.download(*counts_, out.data(), sizeof(out));
    return out;
}

void GpuWork::clear() {
    const std::array<std::uint32_t, stages::kCounts> none {};
    device_.upload(*counts_, none.data(), sizeof(none));
}

void GpuWork::empty(std::uint32_t list) {
    const std::uint32_t none = 0U;
    device_.upload(*counts_, list * sizeof(std::uint32_t), &none, sizeof(none));
}

std::uint32_t GpuWork::steps() {
    std::array<std::uint32_t, stages::kCounts> counts = counted();
    for (; counts[wave_.intersecting] != 0U; counts = counted()) {
        run("moya_intersect", counts[wave_.intersecting]);
        empty(wave_.intersecting);
        run("moya_shade_medium", counted()[stages::kMediumList]);
        empty(stages::kMediumList);
        const std::uint32_t shaded = counted()[stages::kSurfaceList];
        if (wave_.shading == stages::kSortedList && shaded != 0U) {
            run("moya_sort_sum", 1U);
            run("moya_sort", shaded);
        }
        run(inputs_->surfaces.blends != 0U ? "moya_shade_blended" : "moya_shade_surface", shaded);
        empty(stages::kSurfaceList);
        for (const auto & [entry, list] : kAfterSurface) {
            run(entry, counted()[list]);
            empty(list);
        }
        wave_.intersecting = stages::kIntersectLists - 1U - wave_.intersecting;
    }
    return counts[stages::kMissedCount];
}

std::vector<std::uint32_t> GpuWork::marked(std::uint32_t paths) const {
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

void GpuWork::finish(std::uint32_t paths) {
    std::uint32_t missed = steps();
    std::uint32_t ran = paths;
    std::uint32_t waiting = 0;
    std::uint32_t group = paths;
    std::uint32_t stuck = 0;
    while (missed + waiting != 0U) {
        if (!pool_) {
            throw std::logic_error("a path missed a page of texture where no texture is held");
        }
        // one path alone finishes within as many runs as the pool holds pages, when its pages fit
        // in the pool at once
        stuck = missed == ran ? stuck + 1U : 0U;
        if (stuck > 1U && ran > 1U) {
            group = ran / 2U;
            stuck = 0;
        }
        if (ran == 1U && stuck > pool_->slots() + 1U) {
            throw std::runtime_error("a sample reads more pages of texture than the GPU's pool holds, so the texture memory has to be raised");
        }
        pool_->load();
        access_ = pool_->view();
        const std::vector<std::uint32_t> again = marked(paths);
        ran = std::min(group, static_cast<std::uint32_t>(again.size()));
        waiting = static_cast<std::uint32_t>(again.size()) - ran;
        device_.upload(*again_, again.data(), ran * sizeof(std::uint32_t));
        clear();
        run("moya_generate_again", ran);
        missed = steps();
    }
}

stages::Textures GpuWork::held(const texture::Textures & textures) {
    const kernel::texture::Catalog catalog = textures.catalog();
    if (catalog.textures.size == 0U) {
        pool_.reset();
        return stages::Textures { kernel::texture::Pages { .catalog = catalog } };
    }
    if (!pool_ || stamp_ != textures.stamp()) {
        pool_.reset();
        pool_.emplace(device_, textures);
        stamp_ = textures.stamp();
    }
    return pool_->view();
}

void GpuWork::resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) {
    device_.launch(device_.kernels(), "moya_resolve", size, inputs);
}

void GpuWork::count(glm::uvec2 /*size*/) {
    counting_ = true;
    if (!rays_) {
        rays_ = device_.allocate(2U * sizeof(std::uint32_t));
    }
    nearest_ = 0;
    any_ = 0;
    stages_.clear();
    passes_ = 0.0;
}

std::optional<Work::Counts> GpuWork::counts() const {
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
