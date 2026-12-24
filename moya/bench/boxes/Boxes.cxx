/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/*
 * moya_bench_boxes times builds of the CPU device's library against one another. It traces the
 * same rays through the same hierarchies with each, on one thread, and so shows which of two box
 * tests is faster. It needs only a library's headers and none of libmoya, so a compiler and the
 * headers of glm and NanoVDB are enough to build it.
 *
 *   moya_bench_boxes <library> [<library>...]
 *
 * It prints a table of the rays a second of each library over each scene, and how each compares
 * with the first library named. A library that finds other hits than the first fails the run.
 *
 * The hierarchies are its own and simple: each node halves its triangles three times by their
 * centres. libmoya's builder makes better ones, so these rates are not moya_bench's.
 */

#include <moya/bench/boxes/Hierarchy.h>
#include <moya/bench/boxes/Loaded.h>
#include <moya/bench/boxes/Totals.h>
#include <moya/bench/boxes/Traced.h>
#include <moya/bench/boxes/Triangles.h>
#include <moya/bench/Rays.h>
#include <moya/libmoya/device/cpu/Module.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/Launch.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::bench::boxes {

namespace {

namespace cpu = device::cpu;

/** The rays of each kind are a square of this many to a side. **/
constexpr std::uint32_t kSide = 1024;

/** How many times each library traces each set of rays, of which the fastest counts. **/
constexpr int kRounds = 7;

/** The seeds of the scenes' triangles and of the rays. **/
constexpr std::uint32_t kSceneSeed = 7;
constexpr std::uint32_t kRaySeed = 11;

/** The rays in a million, for the rates. **/
constexpr double kMillion = 1.0e6;

/** A grid of about a million small triangles, rippled over x and y from -1 to 1. **/
Triangles ground() {
    constexpr int kCells = 724;
    constexpr float kHeight = 0.05F;
    constexpr float kBox = 2.0F * kHeight;
    constexpr float kWavesAcross = 9.0F;
    constexpr float kWavesUp = 7.0F;
    Triangles out { .name = "small triangles", .points = {}, .low = glm::vec3 { -1.0F, -1.0F, -kBox }, .high = glm::vec3 { 1.0F, 1.0F, kBox } };
    const auto at = [](int column, int row) {
        const float x = -1.0F + (2.0F * static_cast<float>(column) / static_cast<float>(kCells));
        const float y = -1.0F + (2.0F * static_cast<float>(row) / static_cast<float>(kCells));
        return glm::vec3 { x, y, kHeight * std::sin(kWavesAcross * x) * std::cos(kWavesUp * y) };
    };
    for (int row = 0; row < kCells; ++row) {
        for (int column = 0; column < kCells; ++column) {
            const glm::vec3 first = at(column, row);
            const glm::vec3 opposite = at(column + 1, row + 1);
            out.points.insert(out.points.end(), { first, at(column + 1, row), opposite, first, opposite, at(column, row + 1) });
        }
    }
    return out;
}

/** Triangles of a size, their centres drawn evenly inside the box from -1 to 1. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how many triangles, then their size
Triangles scattered(const std::string & name, int count, float size) {
    Triangles out { .name = name, .points = {} };
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run builds the same scene
    std::mt19937 random(kSceneSeed);
    std::uniform_real_distribution<float> across(-1.0F, 1.0F);
    const auto draw = [&]() {
        const float x = across(random);
        const float y = across(random);
        return glm::vec3 { x, y, across(random) };
    };
    for (int triangle = 0; triangle < count; ++triangle) {
        const glm::vec3 centre = draw();
        for (int corner = 0; corner < 3; ++corner) {
            out.points.push_back(centre + (size * draw()));
        }
    }
    return out;
}

/**
 * Loads a library, which stays loaded until the program ends.
 *
 * @throws std::runtime_error when it cannot be loaded, or is not one this build reads
 **/
Loaded load(const std::string & path) {
#ifdef _WIN32
    HMODULE handle = LoadLibraryA(path.c_str());
    if (handle == nullptr) {
        throw std::runtime_error(path + " cannot be loaded");
    }
    // a function's address converts to another function's type, which the table's entry is
    const auto entry = reinterpret_cast<cpu::ModuleEntry>(reinterpret_cast<void (*)()>(GetProcAddress(handle, cpu::kModuleEntry)));
#else
    void * handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        throw std::runtime_error(path + " cannot be loaded");
    }
    const auto entry = reinterpret_cast<cpu::ModuleEntry>(dlsym(handle, cpu::kModuleEntry));
#endif
    const cpu::Module * module = entry == nullptr ? nullptr : entry();
    if (module == nullptr || module->version != cpu::kModuleVersion) {
        throw std::runtime_error(path + " has no table of entry points that this build reads");
    }
    // named by its file, without its directory or its extension
    const std::size_t slash = path.find_last_of("/\\");
    const std::string file = slash == std::string::npos ? path : path.substr(slash + 1U);
    return { .name = file.substr(0, file.find_last_of('.')), .module = module };
}

/** Traces every ray with a library, keeping what it finds and the time when it is the fastest. **/
void trace(const Loaded & library, const cpu::Traversal & traversal, std::vector<kernel::geometry::Ray> & rays, Traced & out) {
    const auto count = static_cast<std::uint32_t>(rays.size());
    out.nearest.resize(rays.size());
    out.any.resize(rays.size());
    const cpu::TraceParams params { .traversal = traversal,
        .rays = { rays.data(), count },
        .nearest = { out.nearest.data(), count },
        .any = { out.any.data(), count },
        .width = count };
    const auto began = std::chrono::steady_clock::now();
    for (std::uint32_t ray = 0; ray < count; ++ray) {
        library.module->trace(params, kernel::Item { .x = ray, .y = 0 });
    }
    out.seconds = std::min(out.seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
}

/** Whether two libraries found the same hits: each at the same distance on the same triangle. **/
bool same(const Traced & left, const Traced & right) {
    return left.any == right.any &&
        std::ranges::equal(left.nearest, right.nearest, [](const kernel::geometry::Hit & one, const kernel::geometry::Hit & other) {
            return one.primitive == other.primitive && one.distance == other.distance && one.uv == other.uv;
        });
}

/** Traces one set of rays through a scene with each library, and prints a row for each. **/
void compare(const std::vector<Loaded> & libraries, const cpu::Traversal & traversal, const std::string & named, std::vector<kernel::geometry::Ray> rays,
    Totals & totals) {
    std::vector<Traced> traced(libraries.size());
    // the libraries take turns, so a processor that slows as it warms slows them alike
    for (int round = 0; round < kRounds; ++round) {
        for (std::size_t at = 0; at < libraries.size(); ++at) {
            trace(libraries[at], traversal, rays, traced[at]);
        }
    }
    const Traced & first = traced.front();
    const auto count = static_cast<double>(rays.size());
    const double met = 100.0 * static_cast<double>(std::ranges::count_if(first.nearest, &kernel::geometry::Hit::found)) / count;
    for (std::size_t at = 0; at < libraries.size(); ++at) {
        const double ratio = first.seconds / traced[at].seconds;
        totals.logs[at] += std::log(ratio);
        std::printf("| %s | %.1f | %s | %.3f | %.3f |\n", named.c_str(), met, libraries[at].name.c_str(), count / traced[at].seconds / kMillion, ratio);
        if (!same(first, traced[at])) {
            std::printf("\n%s finds other hits than %s there.\n\n", libraries[at].name.c_str(), libraries.front().name.c_str());
            totals.agreed = false;
        }
    }
    ++totals.sets;
}

int run(std::span<char *> arguments) {
    if (arguments.empty()) {
        std::fputs("usage: moya_bench_boxes <library> [<library>...]\n", stderr);
        return 2;
    }
    std::vector<Loaded> libraries;
    for (const char * path : arguments) {
        libraries.push_back(load(path));
    }
    std::printf("%u rays of each kind on one thread, the fastest of %d rounds.\n\n", kSide * kSide, kRounds);
    std::printf("| scene | rays | hit %% | library | Mrays/s | against %s |\n|---|---|---:|---|---:|---:|\n", libraries.front().name.c_str());
    Totals totals { .logs = std::vector<double>(libraries.size(), 0.0) };
    for (const Triangles & scene : { ground(), scattered("scattered triangles", 200000, 0.02F), scattered("large triangles", 32, 0.7F) }) {
        Hierarchy hierarchy(scene);
        const cpu::Traversal traversal = hierarchy.traversal();
        compare(libraries, traversal, scene.name + " | coherent", coherent(scene.low, scene.high, kSide), totals);
        compare(libraries, traversal, scene.name + " | incoherent", incoherent(scene.low, scene.high, kSide * kSide, kRaySeed), totals);
    }
    std::printf("\n");
    for (std::size_t at = 1; at < libraries.size(); ++at) {
        std::printf("Over every row, %s runs at %.3f times the rate of %s.\n", libraries[at].name.c_str(), std::exp(totals.logs[at] / totals.sets),
            libraries.front().name.c_str());
    }
    std::printf("%s\n", totals.agreed ? "Every library finds the same hits." : "The libraries do not find the same hits.");
    return totals.agreed ? EXIT_SUCCESS : EXIT_FAILURE;
}

};  // namespace

};  // namespace v3d::moya::bench::boxes

int main(int argc, char * argv[]) {
    try {
        return v3d::moya::bench::boxes::run(std::span(argv, static_cast<std::size_t>(argc)).subspan(1));
    } catch (const std::exception & error) {
        std::fputs("error: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputs("\n", stderr);
        return EXIT_FAILURE;
    } catch (...) {
        std::fputs("error: unrecognised failure\n", stderr);
        return EXIT_FAILURE;
    }
}
