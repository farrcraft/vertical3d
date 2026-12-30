/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/*
 * moya_bench times the new core's hierarchies over fixed scenes. For each scene it gives how long
 * it takes to gather and to build, and the memory its hierarchies take for each primitive. It
 * gives how many coherent and incoherent rays a second the traversal traces, at each instruction
 * set the processor runs. It prints that as one Markdown table. A second table times the
 * integrator over a lit room, and over the same room with a material of textures. It gives the
 * samples a second, the rays a second over the paths, and the shares of the time in traversal, in
 * materials' programs and in texture lookups. A third times the lit room with a compositor's
 * outputs. A fourth times the room filled with fog, the room with a statue that scatters below its
 * surface, and a lock of hair. It gives the shares of the time in tracking through media, in grid
 * lookups and in the hair model. Built with OSL, it times the lit room in OSL beside the same room
 * written in MaterialX's nodes. It gives the time each room's materials take to compile, which for
 * an OSL material holds the time OSL takes to build its group. A fifth times a render session over
 * the painted room. It times the build of each structure from nothing, and after a camera move, an
 * instance move, a material change and a light change. It gives what each build rebuilt and the
 * time from the edit to its first picture. A camera move that rebuilds anything but the film fails
 * the run. Two more time hdMoya, the Hydra render delegate, over each scene written as a USD
 * stage. One gives the delegate's sync of each stage. The other gives its interactive render of
 * the painted room's stage after the same edits, made through USD. Beside each it gives the first
 * picture of a render session over the room, as the editor renders one. A table of sampling times
 * a guided room beside its unguided twin, and a glass ball's caustic walked beside the same caustic
 * with walks off, with the error of each against a converged picture. Built with a GPU back end,
 * it times the first GPU of each back end over the same scenes, in tables of its own. The GPU's
 * table of the integrator gives the shares of the time in each of its stages. A last table times
 * the painted room and a room of many materials, their paths shaded unsorted and then sorted by
 * material.
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/Ending.h>
#include <moya/bench/Edited.h>
#include <moya/bench/Host.h>
#include <moya/bench/Measured.h>
#include <moya/bench/Rays.h>
#include <moya/bench/Sampled.h>
#include <moya/bench/Scenes.h>
#include <moya/bench/Stages.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuLibrary.h>
#include <moya/libmoya/device/Device.h>
#ifdef V3D_MOYA_BENCH_CUDA
#include <moya/libmoya/device/gpu/CudaDevice.h>
#endif
#include <moya/libmoya/device/gpu/GpuDevice.h>
#ifdef V3D_MOYA_BENCH_HIP
#include <moya/libmoya/device/gpu/HipDevice.h>
#endif
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Profile.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#ifdef V3D_MOYA_BENCH_OSL
#include <moya/bench/Compiled.h>
#include <moya/bench/OslShaders.h>
#include <moya/libmoya/material/Library.h>
#endif
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Tracing.h>

#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/pxr.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdGeom/xformOp.h>
#include <pxr/usd/usdLux/rectLight.h>
#include <pxr/usd/usdShade/input.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <expected>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/program_options.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#ifdef _MSC_VER
#include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

namespace v3d::moya::bench {

namespace {

namespace cpu = v3d::moya::device::cpu;

/** A GPU, or why it does not open. **/
using Opened = std::expected<boost::shared_ptr<device::gpu::GpuDevice>, v3d::type::Failure>;

/** The seed the incoherent rays are drawn from. **/
constexpr std::uint32_t kRaySeed = 7;

/**
 * The rays to a side of the square of coherent rays, and how many times each list is traced, in
 * a full run and in a short pass. A short pass's scenes are smaller by the shrink.
 **/
constexpr std::uint32_t kSide = 1024;
constexpr std::uint32_t kRepeats = 3;
constexpr std::uint32_t kQuickSide = 32;
constexpr float kQuickShrink = 256.0F;

/** The lit room's pixels to a side and samples per pixel, in a full run and in a short pass. **/
constexpr std::uint32_t kPixels = 256;
constexpr std::uint32_t kSamples = 16;
constexpr std::uint32_t kQuickPixels = 16;
constexpr std::uint32_t kQuickSamples = 4;

/**
 * How far an interactive edit moves the camera or an instance, the paint's colour it changes to,
 * and the rect light's intensity it changes to.
 **/
constexpr float kEditStep = 0.05F;
constexpr glm::vec3 kRepaint { 0.2F, 0.5F, 0.7F };
constexpr float kBrighter = 4.0F;

/**
 * How long a host of the delegate waits between two looks at its buffer for a picture, and
 * between two looks at whether the render has converged.
 **/
constexpr std::chrono::milliseconds kPicturePoll { 1 };
constexpr std::chrono::milliseconds kSettlePoll { 10 };

/** The width of the image a list of rays is laid over, so a launch reaches each. **/
constexpr std::uint32_t kRow = 256;

/** A million, the rays a rate is given in, and the milliseconds in a second. **/
constexpr double kMillion = 1.0e6;
constexpr double kMilliseconds = 1000.0;

/**
 * The processor's leaves that name it: the one that gives the highest extended leaf, and the
 * first of the three that hold the name, sixteen characters each. Only an x86 processor has
 * them, so only an x86 build reads them.
 **/
#if defined(_MSC_VER) || defined(__x86_64__) || defined(__i386__)
constexpr unsigned int kExtended = 0x80000000U;
constexpr unsigned int kBrand = 0x80000002U;
#endif
constexpr unsigned int kBrandLeaves = 3;

/**
 * The stages of a pass on the GPU that the GPU's table of the integrator gives a column each, by
 * the names the device counts them by. A last column sums every other stage.
 **/
constexpr std::array<std::string_view, 4> kStageColumns { "intersect", "shade_medium", "shade_surface", "shadow" };

/** The processor's name, as it gives it, or "an unnamed processor" where it gives none. **/
std::string processor() {
    std::array<int, static_cast<std::size_t>(kBrandLeaves) * 4U> brand {};
#ifdef _MSC_VER
    std::array<int, 4> registers {};
    __cpuid(registers.data(), static_cast<int>(kExtended));
    if (static_cast<unsigned int>(registers[0]) >= kBrand + kBrandLeaves - 1U) {
        for (unsigned int leaf = 0; leaf < kBrandLeaves; ++leaf) {
            __cpuid(brand.data() + (static_cast<std::ptrdiff_t>(leaf) * 4), static_cast<int>(kBrand + leaf));
        }
    }
#elif defined(__x86_64__) || defined(__i386__)
    if (__get_cpuid_max(kExtended, nullptr) >= kBrand + kBrandLeaves - 1U) {
        for (unsigned int leaf = 0; leaf < kBrandLeaves; ++leaf) {
            unsigned int * at = reinterpret_cast<unsigned int *>(brand.data()) + (leaf * 4U);
            __get_cpuid(kBrand + leaf, at, at + 1, at + 2, at + 3);
        }
    }
#endif
    std::string out(reinterpret_cast<const char *>(brand.data()), strnlen(reinterpret_cast<const char *>(brand.data()), sizeof(brand)));
    out.erase(0, out.find_first_not_of(' '));
    out.erase(out.find_last_not_of(' ') + 1);
    return out.empty() ? std::string("an unnamed processor") : out;
}

/** The seconds a call takes. **/
double seconds(const std::function<void()> & call) {
    const auto start = std::chrono::steady_clock::now();
    call();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

/** The bytes an assembly's hierarchies take: their nodes, references, instances and keys. **/
std::size_t bytesOf(const accel::Assembly & assembly) {
    return (assembly.nodes.size() * sizeof(cpu::Node)) + (assembly.motionNodes.size() * sizeof(cpu::MotionNode)) +
        (assembly.references.size() * sizeof(std::uint32_t)) + (assembly.instances.size() * sizeof(cpu::Instance)) +
        (assembly.keys.size() * sizeof(kernel::geometry::Key));
}

/** How many primitives the prototypes hold, each geometry's once however often it is placed. **/
std::size_t primitivesOf(const geometry::Prototypes & prototypes) {
    std::size_t out = 0;
    for (const geometry::Geometry & geometry : prototypes.geometries) {
        out += geometry.count;
    }
    return out;
}

/**
 * The fastest of some traces of a list, in millions of rays a second, and the share that met. The
 * rays are in the device's memory before the traces are timed, and their hits are read after, so
 * a rate is of the traversal alone on every device.
 *
 * @throws std::runtime_error when the device cannot run kernel code
 **/
std::pair<double, double> rate(device::Device & device, const view::Tracing & tracing, const std::vector<kernel::geometry::Ray> & rays,
    std::uint32_t repeats) {
    const boost::shared_ptr<device::Work> work = device.work();
    if (const std::expected<void, v3d::type::Failure> ready = work->ready(); !ready) {
        throw std::runtime_error(ready.error().describe());
    }
    const boost::shared_ptr<device::Buffer> input = device::uploaded(device, rays);
    const boost::shared_ptr<device::Buffer> nearest = device.allocate(rays.size() * sizeof(kernel::geometry::Hit));
    const boost::shared_ptr<device::Buffer> any = device.allocate(rays.size() * sizeof(std::uint32_t));
    const auto width = static_cast<std::uint32_t>(std::min<std::size_t>(rays.size(), kRow));
    const glm::uvec2 size { width, static_cast<std::uint32_t>((rays.size() + width - 1) / width) };
    const device::Work::RayInputs inputs { .rays = device::view<kernel::geometry::Ray>(*input),
        .nearest = device::view<kernel::geometry::Hit>(*nearest),
        .any = device::view<std::uint32_t>(*any),
        .width = width };
    double fastest = std::numeric_limits<double>::infinity();
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        fastest = std::min(fastest, seconds([&]() {
            work->trace(size, inputs, tracing.traversal());
        }));
    }
    std::vector<kernel::geometry::Hit> hits(rays.size());
    device.download(*nearest, hits.data(), hits.size() * sizeof(kernel::geometry::Hit));
    const auto met = static_cast<std::size_t>(std::ranges::count_if(hits, [](const kernel::geometry::Hit & hit) { return hit.found(); }));
    return { static_cast<double>(rays.size()) / fastest / kMillion, 100.0 * static_cast<double>(met) / static_cast<double>(rays.size()) };
}

/**
 * The picture a render gave.
 *
 * @throws std::runtime_error with why the render stopped
 **/
film::Snapshot pictureOf(const integrate::Rendered & rendered) {
    if (!rendered) {
        throw std::runtime_error(rendered.error().describe());
    }
    return *rendered;
}

/**
 * Whether a session's advance ran a pass.
 *
 * @throws std::runtime_error with why the session cannot go on
 **/
bool ranOf(const std::expected<bool, v3d::type::Failure> & advanced) {
    if (!advanced) {
        throw std::runtime_error(advanced.error().describe());
    }
    return *advanced;
}

/** A number written to a count of decimal places. **/
std::string fixed(double value, int places) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(places) << value;
    return out.str();
}

/** The instruction sets to time: the one named, or every one the processor runs. **/
std::vector<cpu::Isa> isasOf(const std::string & named) {
    std::vector<cpu::Isa> out;
    for (const cpu::Isa isa : cpu::kIsas) {
        if (isa <= device::newestIsa() && (named.empty() || named == device::isaName(isa))) {
            out.push_back(isa);
        }
    }
    if (out.empty()) {
        throw std::invalid_argument("this processor runs no instruction set named " + named);
    }
    return out;
}

/**
 * Times the integrator over a scene on a device. The scene is rendered some times,
 * timed, and the fastest gives the samples a second. It is rendered once more, counted, for its
 * rays and the shares of its time. The counted render times every ray and every piece of work it
 * tallies, so its own time is not used. The rays a second are the counted render's rays over the
 * fastest timed render's time.
 **/
Measured measured(device::Device & device, const scene::Scene & scene, std::uint32_t repeats, const boost::shared_ptr<log::Logger> & logger) {
    integrate::Profile timed { .seconds = std::numeric_limits<double>::infinity() };
    film::Snapshot picture;
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        integrate::Profile once;
        picture = pictureOf(integrate::render(device, scene, logger, v3d::colour::Config(), {}, &once));
        timed.seconds = std::min(timed.seconds, once.seconds);
    }
    Measured out;
    out.counted.counted = true;
    pictureOf(integrate::render(device, scene, logger, v3d::colour::Config(), {}, &out.counted));
    std::uint64_t taken = 0;
    for (const std::uint32_t count : picture.samples) {
        taken += count;
    }
    const auto rays = static_cast<double>(out.counted.nearest + out.counted.any);
    out.samples = static_cast<double>(taken) / timed.seconds / kMillion;
    out.rays = rays / timed.seconds / kMillion;
    out.perSample = rays / static_cast<double>(taken);
    return out;
}

/**
 * Times the integrator over a lit scene at each instruction set, as measured() does, and prints a
 * row of the second table for each. It gives the shares of the counted render's time in
 * traversal, programs and texture lookups.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the samples per pixel
void lit(const std::string & name, const scene::Scene & room, const std::vector<cpu::Isa> & isas, std::uint32_t side, std::uint32_t samples,
    std::uint32_t repeats) {
    // what a render reports, such as a texture it cannot read, goes to the log
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const std::size_t primitives = primitivesOf(geometry::gather(room, logger));
    for (const cpu::Isa isa : isas) {
        device::CpuDevice device(0, isa);
        const Measured got = measured(device, room, repeats, logger);
        std::cout << "| " << name << " | " << device::isaName(isa) << " | " << primitives << " | " << (side * side) << " | " << samples << " | "
                  << fixed(got.samples, 3) << " | " << fixed(got.rays, 3) << " | " << fixed(got.perSample, 2) << " | "
                  << fixed(100.0 * got.counted.traversal, 1) << " | " << fixed(100.0 * got.counted.programs, 1) << " | "
                  << fixed(100.0 * got.counted.lookups, 1) << " |\n";
    }
}

/**
 * Times the integrator over a scene of media, subsurface or hair at each instruction set, as
 * measured() does, and prints a row of the fourth table for each. It gives the shares of the
 * counted render's time in traversal, tracking through media, the volumes' grid lookups,
 * materials' programs and the hair model. Tracking's share holds the traversal, grid lookups and
 * programs it makes.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the samples per pixel
void media(const std::string & name, const scene::Scene & scene, const std::vector<cpu::Isa> & isas, std::uint32_t side, std::uint32_t samples,
    std::uint32_t repeats) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const std::size_t primitives = primitivesOf(geometry::gather(scene, logger));
    for (const cpu::Isa isa : isas) {
        device::CpuDevice device(0, isa);
        const Measured got = measured(device, scene, repeats, logger);
        std::cout << "| " << name << " | " << device::isaName(isa) << " | " << primitives << " | " << (side * side) << " | " << samples << " | "
                  << fixed(got.samples, 3) << " | " << fixed(got.rays, 3) << " | " << fixed(got.perSample, 2) << " | "
                  << fixed(100.0 * got.counted.traversal, 1) << " | " << fixed(100.0 * got.counted.tracking, 1) << " | "
                  << fixed(100.0 * got.counted.grids, 1) << " | " << fixed(100.0 * got.counted.programs, 1) << " | "
                  << fixed(100.0 * got.counted.hair, 1) << " |\n";
    }
}

/**
 * Times the integrator over the lit room and over the room with its outputs on a device, and
 * keeps the fastest of some renders of each. It prints a row of the third table, named by the
 * label. The
 * row gives the room with outputs' samples a second and that rate as a share of the plain room's.
 * It also gives the shares of its time the host took after each pass, to add Cryptomatte coverage
 * and to join deep lists. Taken is the samples each render takes.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the samples taken, then the repeats
void outputs(device::Device & device, const std::string & label, const scene::Scene & plain, const scene::Scene & covered, double taken,
    std::uint32_t repeats) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    integrate::Profile fastest { .seconds = std::numeric_limits<double>::infinity() };
    integrate::Profile fastestPlain { .seconds = std::numeric_limits<double>::infinity() };
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        integrate::Profile once;
        pictureOf(integrate::render(device, plain, logger, v3d::colour::Config(), {}, &once));
        fastestPlain = once.seconds < fastestPlain.seconds ? once : fastestPlain;
        pictureOf(integrate::render(device, covered, logger, v3d::colour::Config(), {}, &once));
        fastest = once.seconds < fastest.seconds ? once : fastest;
    }
    std::cout << "| lit room with outputs | " << label << " | " << fixed(taken / fastest.seconds / kMillion, 3) << " | "
              << fixed(100.0 * fastestPlain.seconds / fastest.seconds, 1) << " | " << fixed(100.0 * fastest.coverage / fastest.seconds, 1) << " | "
              << fixed(100.0 * fastest.deep / fastest.seconds, 1) << " |\n";
}

#ifdef V3D_MOYA_BENCH_OSL
/**
 * Prints the OSL tables. The first times the integrator over the OSL room and its twin in
 * MaterialX at each instruction set, as lit() does. A program's share holds the OSL groups it
 * runs. The second gives the milliseconds each room's materials take to compile, and for the OSL
 * room the milliseconds its material's shader takes to compile from its source, each the fastest
 * of some. The OSL room's shaders are written where the system keeps temporary files, and the room
 * reads them compiled.
 *
 * @throws std::runtime_error when moya_osl or MaterialX's libraries cannot be loaded, a shader
 *         does not compile, or a material compiles with a report
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scale, side, samples, then repeats
void oslRooms(const std::vector<cpu::Isa> & isas, float scale, std::uint32_t pixels, std::uint32_t samples, std::uint32_t repeats) {
    const OslShaders sources = oslSources((boost::filesystem::temp_directory_path() / "moya_bench_osl").string());
    const auto [patternSeconds, pattern] = compiledSource(sources.pattern, repeats);
    const auto [surfaceSeconds, surface] = compiledSource(sources.surface, repeats);
    const boost::shared_ptr<scene::Scene> written = oslRoom(scale, pixels, samples, OslShaders { .pattern = pattern, .surface = surface });
    const boost::shared_ptr<scene::Scene> twin = oslTwinRoom(scale, pixels, samples);
    std::cout << "\n| osl scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | program % | "
                 "texture % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    lit("OSL room", *written, isas, pixels, samples, repeats);
    lit("OSL room in MaterialX", *twin, isas, pixels, samples, repeats);

    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        throw std::runtime_error(library.error().describe());
    }
    std::cout << "\n| compiled | material | shader ms | material ms |\n";
    std::cout << "|---|---|---:|---:|\n";
    const auto row = [&](const char * room, const scene::Scene & scene, const char * name, const std::string & shader) {
        std::cout << "| " << room << " | " << name << " | " << shader << " | " << fixed(compiledMaterial(*library, scene, name, repeats) * kMilliseconds, 2)
                  << " |\n";
    };
    row("OSL room", *written, "floor", fixed(patternSeconds * kMilliseconds, 2));
    row("OSL room", *written, "walls", fixed(surfaceSeconds * kMilliseconds, 2));
    row("OSL room in MaterialX", *twin, "floor", "-");
    row("OSL room in MaterialX", *twin, "walls", "-");
}
#endif

/** The painted room's edits, each of one kind: its name in the table, and what it changes. **/
std::vector<std::pair<const char *, std::function<void(scene::Scene &)>>> edits() {
    const auto moved = [](scene::Scene & room, const char * kind, const char * name, const glm::vec3 & by) {
        const scene::Handle object = *room.find(kind, name);
        const glm::mat4 was = room.value(object, "transform").matrixAt(0);
        room.set(object, "transform", scene::Value::matrix(glm::translate(glm::mat4(1.0F), by) * was));
    };
    return {
        { "camera move", [moved](scene::Scene & room) { moved(room, "camera", "camera", { kEditStep, 0.0F, 0.0F }); } },
        { "instance move", [moved](scene::Scene & room) { moved(room, "instance", "walls", { 0.0F, kEditStep, 0.0F }); } },
        { "material change", [](scene::Scene & room) { room.set(*room.find("shader", "paint"), "base_color", scene::Value::colour(kRepaint)); } },
        { "light change", [](scene::Scene & room) { room.set(*room.find("rectLight", "rect"), "intensity", scene::Value::number(kBrighter)); } },
    };
}

/** What a build rebuilt, in words, or "nothing". **/
std::string rebuiltOf(const integrate::Built & built) {
    std::vector<std::string> parts;
    const auto counted = [&parts](std::size_t count, const char * what) {
        if (count != 0U) {
            parts.push_back(std::to_string(count) + " " + what);
        }
    };
    counted(built.geometries, "geometries");
    counted(built.groups, "groups");
    counted(built.compiled, "materials");
    counted(built.madeLights, "lights");
    if (built.tree) {
        parts.emplace_back("light tree");
    }
    if (built.laidOut) {
        parts.emplace_back("volumes");
    }
    if (built.madeSurfaces) {
        parts.emplace_back("surfaces");
    }
    if (built.madeFilter) {
        parts.emplace_back("filter");
    }
    if (built.madeFilm) {
        parts.emplace_back("film");
    }
    std::string out;
    for (const std::string & part : parts) {
        out += (out.empty() ? "" : ", ") + part;
    }
    return out.empty() ? std::string("nothing") : out;
}

/**
 * Times a render session over a room on a device, for each build: from nothing, then after each
 * edit. Each build gives the seconds of each structure's build, what it rebuilt, and the seconds
 * from the edit to the session's first picture, which is coarse. The session samples each version
 * to its end before the next edit.
 *
 * @throws std::runtime_error when a camera move rebuilds anything but the film, the built-in
 *         configuration cannot show its default display, or the session cannot go on
 **/
std::vector<Edited> sessionEdits(device::Device & device, const std::function<boost::shared_ptr<scene::Scene>()> & make) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const boost::shared_ptr<scene::Scene> room = make();
    const v3d::colour::Config config;
    integrate::Session session(device, *room, logger, config);
    auto began = std::chrono::steady_clock::now();
    double first = -1.0;
    const std::expected<void, v3d::type::Failure> shown = session.show({ .shown = [&](const integrate::Picture &) {
        if (first < 0.0) {
            first = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        }
    } });
    if (!shown) {
        throw std::runtime_error(shown.error().describe());
    }
    std::vector<Edited> out;
    const auto timed = [&](const std::string & name) {
        began = std::chrono::steady_clock::now();
        first = -1.0;
        ranOf(session.advance());
        out.push_back(Edited { .edit = name, .built = session.lastBuild(), .first = first });
        while (ranOf(session.advance())) {
        }
    };
    timed("from nothing");
    for (const auto & [name, change] : edits()) {
        change(*room);
        room->commit();
        session.edited();
        timed(name);
        if (std::string(name) == "camera move" && rebuiltOf(out.back().built) != "nothing") {
            throw std::runtime_error("a camera move rebuilt " + rebuiltOf(out.back().built));
        }
    }
    return out;
}

/**
 * Times a render session over a room on a device, as sessionEdits() does, and prints a row of the
 * fifth table for each build, named by the label. A row gives the milliseconds of each
 * structure's build, what it rebuilt, and the milliseconds from the edit to the first picture.
 **/
void interactive(device::Device & device, const std::string & label, const std::function<boost::shared_ptr<scene::Scene>()> & make) {
    for (const Edited & edited : sessionEdits(device, make)) {
        const integrate::Built & built = edited.built;
        std::cout << "| painted room | " << label << " | " << edited.edit << " | " << fixed(built.geometry * kMilliseconds, 1) << " | "
                  << fixed(built.surfaces * kMilliseconds, 1) << " | " << fixed(built.volumes * kMilliseconds, 1) << " | "
                  << fixed(built.textures * kMilliseconds, 1) << " | " << fixed(built.lights * kMilliseconds, 1) << " | "
                  << fixed(built.filter * kMilliseconds, 1) << " | " << fixed(built.film * kMilliseconds, 1) << " | " << rebuiltOf(built) << " | "
                  << fixed(edited.first * kMilliseconds, 1) << " |\n";
    }
}

/**
 * The fastest of some syncs of a stage through the delegate, in seconds: from making the render
 * index over the stage to the end of its sync, which leaves the delegate's scene committed. The
 * delegate is loaded before, and the host torn down after, outside the time.
 **/
double synced(const PXR_NS::UsdStageRefPtr & stage, std::uint32_t repeats) {
    double fastest = std::numeric_limits<double>::infinity();
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = Host::loaded();
        std::optional<Host> host;
        fastest = std::min(fastest, seconds([&]() {
            host.emplace(std::move(delegate), stage, 1U);
            host->sync();
        }));
    }
    return fastest;
}

/** The painted room's stage's edits, made through USD, each as edits() makes it of the room. **/
std::vector<std::pair<const char *, std::function<void(const PXR_NS::UsdStageRefPtr &)>>> stageEdits() {
    const auto moved = [](const PXR_NS::UsdStageRefPtr & stage, const std::string & name, const glm::vec3 & by) {
        const PXR_NS::UsdGeomXformable placed(stage->GetPrimAtPath(worldPath(name)));
        bool resets = false;
        const std::vector<PXR_NS::UsdGeomXformOp> ops = placed.GetOrderedXformOps(&resets);
        PXR_NS::GfMatrix4d was;
        ops.front().Get(&was);
        // USD's matrices act on rows, so the move comes after the transform
        ops.front().Set(was * PXR_NS::GfMatrix4d().SetTranslate(PXR_NS::GfVec3d(by.x, by.y, by.z)));
    };
    return {
        { "camera move", [moved](const PXR_NS::UsdStageRefPtr & stage) { moved(stage, "camera", { kEditStep, 0.0F, 0.0F }); } },
        { "instance move", [moved](const PXR_NS::UsdStageRefPtr & stage) { moved(stage, "walls", { 0.0F, kEditStep, 0.0F }); } },
        { "material change",
            [](const PXR_NS::UsdStageRefPtr & stage) {
                PXR_NS::UsdShadeShader::Get(stage, shaderPath("paint", "paint"))
                    .GetInput(PXR_NS::TfToken("base_color"))
                    .Set(PXR_NS::GfVec3f(kRepaint.x, kRepaint.y, kRepaint.z));
            } },
        { "light change", [](const PXR_NS::UsdStageRefPtr & stage) { PXR_NS::UsdLuxRectLight::Get(stage, worldPath("rect")).GetIntensityAttr().Set(kBrighter); } },
    };
}

/**
 * Executes the pass until the delegate's render has converged, as a host that waits does.
 *
 * @throws std::runtime_error with why the render failed
 **/
void settled(Host & host) {
    while (!host.converged()) {
        std::this_thread::sleep_for(kSettlePoll);
        host.execute();
    }
    if (const std::string failure = host.failure(); !failure.empty()) {
        throw std::runtime_error("hdMoya's render failed - " + failure);
    }
}

/**
 * The seconds from a time to the first picture the delegate writes to the host's buffer. The
 * buffer is read every kPicturePoll, so the time is that coarse.
 *
 * @throws std::runtime_error when the render fails, or converges with no picture
 **/
double firstPicture(Host & host, std::chrono::steady_clock::time_point began) {
    while (!host.shown()) {
        if (host.converged()) {
            const std::string failure = host.failure();
            throw std::runtime_error(failure.empty() ? std::string("hdMoya's render converged with no picture") : "hdMoya's render failed - " + failure);
        }
        std::this_thread::sleep_for(kPicturePoll);
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
}

/**
 * Times the delegate's interactive render of the painted room's stage, for each build: from
 * nothing, then after each edit, made through USD. Each build gives the seconds from the edit to
 * the end of the host's sync and execute, what it rebuilt, and the seconds from the edit to the
 * first picture. The render samples each version to its end before the next edit.
 *
 * @throws std::runtime_error when the delegate cannot be loaded, renders on another device than
 *         the CPU, or its render fails
 **/
std::vector<Edited> stageEditsTimed(const PXR_NS::UsdStageRefPtr & stage, std::uint32_t side) {
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = Host::loaded();
    std::vector<Edited> out;
    auto began = std::chrono::steady_clock::now();
    std::optional<Host> host;
    host.emplace(std::move(delegate), stage, side);
    const auto timed = [&](const std::string & name) {
        host->sync();
        host->execute();
        const double sync = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        const double first = firstPicture(*host, began);
        settled(*host);
        out.push_back(Edited { .edit = name, .built = host->built(), .first = first, .sync = sync });
    };
    timed("from nothing");
    if (host->device() != device::CpuDevice().name()) {
        throw std::runtime_error("hdMoya rendered the painted room on " + host->device() + ", not the CPU");
    }
    for (const auto & [name, change] : stageEdits()) {
        host->blank();
        began = std::chrono::steady_clock::now();
        change(stage);
        timed(name);
    }
    return out;
}

/**
 * Prints the stages' tables. The first gives the delegate's sync of each fixed scene's stage and
 * the painted room's. The second gives the delegate's interactive render of the painted room's
 * stage. Beside each build it gives the first picture of a render session over the room, as the
 * editor renders one. The session runs on the CPU at the same instruction set.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scale, side, samples, then repeats
void stages(float scale, std::uint32_t pixels, std::uint32_t samples, std::uint32_t repeats) {
    std::cout << "\n| stage | primitives | sync ms |\n";
    std::cout << "|---|---:|---:|\n";
    std::vector<Fixed> each = scenes(scale);
    each.push_back(Fixed { .name = "painted room", .scene = paintedRoom(scale, pixels, samples) });
    for (const Fixed & scene : each) {
        const std::size_t primitives = primitivesOf(geometry::gather(*scene.scene, {}));
        std::cout << "| " << scene.name << " stage | " << primitives << " | " << fixed(synced(stageOf(*scene.scene), repeats) * kMilliseconds, 1) << " |\n";
    }

    std::cout << "\n| stage interactive | isa | edit | sync ms | rebuilt | first picture ms | session's first picture ms |\n";
    std::cout << "|---|---|---|---:|---|---:|---:|\n";
    const std::vector<Edited> delegated = stageEditsTimed(stageOf(*paintedRoom(scale, pixels, samples)), pixels);
    device::CpuDevice device;
    const std::vector<Edited> session = sessionEdits(device, [scale, pixels, samples] { return paintedRoom(scale, pixels, samples); });
    for (std::size_t build = 0; build < delegated.size() && build < session.size(); ++build) {
        const Edited & row = delegated[build];
        std::cout << "| painted room stage | " << device::isaName(device.isa()) << " | " << row.edit << " | " << fixed(row.sync * kMilliseconds, 1) << " | "
                  << rebuiltOf(row.built) << " | " << fixed(row.first * kMilliseconds, 1) << " | "
                  << fixed(session[build].first * kMilliseconds, 1) << " |\n";
    }
}

/** Each column's share of a counted render's time on the GPU, in percent. **/
std::array<double, kStageColumns.size() + 1U> stagesOf(const integrate::Profile & counted) {
    std::array<double, kStageColumns.size() + 1U> out {};
    for (const auto & [name, share] : counted.kernels) {
        const auto column = static_cast<std::size_t>(std::ranges::find(kStageColumns, name) - kStageColumns.begin());
        out[column] += 100.0 * share;
    }
    return out;
}

/**
 * Times the GPU's traversal over each fixed scene, and prints a row of the GPU's first table for
 * each. It gives the milliseconds to gather the scene and to build its hierarchies, those the host
 * assembles and the back end's from them, and the rates of coherent and incoherent rays.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the repeats
void traced(device::gpu::GpuDevice & gpu, float scale, std::uint32_t side, std::uint32_t repeats) {
    for (const Fixed & scene : scenes(scale)) {
        geometry::Prototypes prototypes;
        const double gathered = seconds([&]() {
            prototypes = geometry::gather(*scene.scene, {});
        });
        const std::vector<kernel::geometry::Ray> straight = coherent(scene.low, scene.high, side);
        const std::vector<kernel::geometry::Ray> scattered = incoherent(scene.low, scene.high, side * side, kRaySeed);
        const auto start = std::chrono::steady_clock::now();
        const accel::Assembly assembly = accel::assemble(gpu.host(), prototypes);
        const view::Tracing tracing(gpu, prototypes, assembly);
        const double built = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        const auto [straightRate, straightMet] = rate(gpu, tracing, straight, repeats);
        const auto [scatteredRate, scatteredMet] = rate(gpu, tracing, scattered, repeats);
        std::cout << "| " << scene.name << " | " << gpu.name() << " | " << primitivesOf(prototypes) << " | " << fixed(gathered * kMilliseconds, 1) << " | "
                  << fixed(built * kMilliseconds, 1) << " | " << fixed(straightRate, 2) << " | " << fixed(straightMet, 1) << " | " << fixed(scatteredRate, 2)
                  << " | " << fixed(scatteredMet, 1) << " |\n";
    }
}

/**
 * Times the integrator on the GPU over a scene, as measured() does, and prints a row of the GPU's
 * table of the integrator. It gives the shares of the counted render's time in the stages that
 * intersect, shade a medium, shade a surface and trace shadow rays, and in every other stage.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the samples per pixel
void integrated(device::gpu::GpuDevice & gpu, const std::string & name, const scene::Scene & scene, std::uint32_t side, std::uint32_t samples,
    std::uint32_t repeats) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const std::size_t primitives = primitivesOf(geometry::gather(scene, logger));
    const Measured got = measured(gpu, scene, repeats, logger);
    std::cout << "| " << name << " | " << gpu.name() << " | " << primitives << " | " << (side * side) << " | " << samples << " | " << fixed(got.samples, 3)
              << " | " << fixed(got.rays, 3) << " | " << fixed(got.perSample, 2);
    for (const double share : stagesOf(got.counted)) {
        std::cout << " | " << fixed(share, 1);
    }
    std::cout << " |\n";
}

/**
 * Times the integrator on the GPU over a scene, its paths unsorted and then sorted by material, the
 * fastest of some renders of each, and prints a row of the GPU's table of sorting. It gives the
 * samples a second of each, and the sorted rate as a share of the unsorted. A scene of fewer
 * materials than the device sorts runs unsorted both times.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the side, then the samples per pixel
void sorting(device::gpu::GpuDevice & gpu, const std::string & name, const scene::Scene & scene, std::uint32_t side, std::uint32_t samples,
    std::uint32_t repeats) {
    const boost::shared_ptr<log::Logger> logger = boost::make_shared<log::Logger>();
    const double taken = static_cast<double>(side) * side * samples;
    const auto fastest = [&](bool sorted) {
        gpu.sorting(sorted);
        double out = std::numeric_limits<double>::infinity();
        for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
            integrate::Profile once;
            pictureOf(integrate::render(gpu, scene, logger, v3d::colour::Config(), {}, &once));
            out = std::min(out, once.seconds);
        }
        return out;
    };
    const double unsorted = fastest(false);
    const double sorted = fastest(true);
    gpu.sorting(true);
    std::cout << "| " << name << " | " << gpu.name() << " | " << fixed(taken / unsorted / kMillion, 3) << " | " << fixed(taken / sorted / kMillion, 3)
              << " | " << fixed(100.0 * unsorted / sorted, 1) << " |\n";
}

/**
 * The first GPU of each back end the build has, CUDA's and then HIP's, as Devices tries them,
 * each with the back end's name.
 **/
std::vector<std::pair<std::string, Opened>> backends(device::CpuDevice & host) {
    std::vector<std::pair<std::string, Opened>> out;
    const auto widened = [](const auto & device) { return boost::shared_ptr<device::gpu::GpuDevice>(device); };
#ifdef V3D_MOYA_BENCH_CUDA
    out.emplace_back("CUDA", device::gpu::CudaDevice::open(host).transform(widened));
#endif
#ifdef V3D_MOYA_BENCH_HIP
    out.emplace_back("HIP", device::gpu::HipDevice::open(host).transform(widened));
#endif
    static_cast<void>(host);
    static_cast<void>(widened);
    return out;
}

/**
 * Prints one GPU's tables: each of the CPU's tables over the same scenes, then the painted room
 * and a room of many materials shaded unsorted and sorted, and the table of sampling. The GPU's
 * table of the integrator gives the shares of the time in its stages where the CPU's gives them in
 * traversal and the rest, and its first table has no column of bytes.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the sides, the samples, then the repeats
void timed(device::gpu::GpuDevice & on, float scale, std::uint32_t side, std::uint32_t pixels, std::uint32_t samples, std::uint32_t repeats) {
    std::cout << "\nmoya_bench on " << on.name() << ", at a scale of " << scale << ", " << (side * side) << " rays of each kind, the fastest of "
              << repeats << ".\n\n";
    std::cout << "| gpu scene | gpu | primitives | gather ms | build ms | coherent Mrays/s | hit % | incoherent Mrays/s | hit % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|\n";
    traced(on, scale, side, repeats);
    std::cout << "\n| gpu scene | gpu | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | intersect % | medium % | "
                 "surface % | shadow % | other stages % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    integrated(on, "lit room", *litRoom(scale, pixels, samples), pixels, samples, repeats);
    const std::string image = (boost::filesystem::temp_directory_path() / "moya_bench_image.exr").string();
    integrated(on, "textured room", *texturedRoom(scale, pixels, samples, image), pixels, samples, repeats);
    const std::string grid = (boost::filesystem::temp_directory_path() / "moya_bench_fog.vdb").string();
    integrated(on, "fog room", *fogRoom(scale, pixels, samples, grid), pixels, samples, repeats);
    integrated(on, "subsurface room", *subsurfaceRoom(scale, pixels, samples), pixels, samples, repeats);
    integrated(on, "hair lock", *hairLock(scale, pixels, samples), pixels, samples, repeats);
    std::cout << "\n| outputs | gpu | Msamples/s | rate of the lit room % | coverage % | deep % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|\n";
    outputs(on, on.name(), *litRoom(scale, pixels, samples), *outputRoom(scale, pixels, samples), static_cast<double>(pixels) * pixels * samples, repeats);
    std::cout << "\n| interactive | gpu | edit | geometry ms | surfaces ms | volumes ms | textures ms | lights ms | filter ms | film ms | rebuilt | "
                 "first picture ms |\n";
    std::cout << "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|\n";
    interactive(on, on.name(), [scale, pixels, samples] { return paintedRoom(scale, pixels, samples); });
    std::cout << "\n| sorted scene | gpu | unsorted Msamples/s | sorted Msamples/s | sorted rate of unsorted % |\n";
    std::cout << "|---|---|---:|---:|---:|\n";
    sorting(on, "painted room", *paintedRoom(scale, pixels, samples), pixels, samples, repeats);
    sorting(on, "mixed room", *mixedRoom(scale, pixels, samples), pixels, samples, repeats);
    sampled(on, scale < 1.0F, repeats);
}

/**
 * Prints the tables of the first GPU of each back end the build has. A back end whose GPU does not
 * open says that it times no GPU, and why, and so does a build with no GPU back end.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the sides, the samples, then the repeats
void gpu(float scale, std::uint32_t side, std::uint32_t pixels, std::uint32_t samples, std::uint32_t repeats) {
    device::CpuDevice host;
    const std::vector<std::pair<std::string, Opened>> each = backends(host);
    if (each.empty()) {
        std::cout << "\nThis build has no GPU back end, so no GPU is timed.\n";
    }
    for (const auto & [name, opened] : each) {
        if (!opened) {
            std::cout << "\nNo " << name << " GPU is timed: " << opened.error().describe() << "\n";
            continue;
        }
        timed(**opened, scale, side, pixels, samples, repeats);
    }
}

int run(int argc, char * argv[]) {
    boost::program_options::options_description described("Allowed options");
    described.add_options()("help", "produce help message")(
        "quick", "a short pass: the scenes 256 times smaller, 1024 rays of each kind, each traced once")(
        "isa", boost::program_options::value<std::string>(), "time one instruction set only, by the name the table gives it")(
        "gpu", "time the GPUs' tables alone, in a build with a GPU back end");
    boost::program_options::variables_map options;
    boost::program_options::store(boost::program_options::parse_command_line(argc, argv, described), options);
    boost::program_options::notify(options);
    if (options.count("help") != 0) {
        std::cout << described << "\n";
        return EXIT_SUCCESS;
    }
    // a short pass's scenes are 256 times smaller, and its 1024 rays of each kind are traced once
    const bool quick = options.count("quick") != 0;
    const float scale = quick ? 1.0F / kQuickShrink : 1.0F;
    const std::uint32_t side = quick ? kQuickSide : kSide;
    const std::uint32_t repeats = quick ? 1U : kRepeats;
    const std::vector<cpu::Isa> isas = isasOf(options.count("isa") != 0 ? options["isa"].as<std::string>() : std::string());
    const std::uint32_t pixels = quick ? kQuickPixels : kPixels;
    const std::uint32_t samples = quick ? kQuickSamples : kSamples;
    if (options.count("gpu") != 0) {
        gpu(scale, side, pixels, samples, repeats);
        return EXIT_SUCCESS;
    }

    std::cout << "moya_bench on " << processor() << ", " << std::thread::hardware_concurrency() << " threads, at a scale of "
              << scale << ", " << (side * side) << " rays of each kind, the fastest of " << repeats << ".\n\n";
    std::cout << "| scene | isa | primitives | gather ms | build ms | bytes per primitive | coherent Mrays/s | hit % | incoherent Mrays/s | hit % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const Fixed & scene : scenes(scale)) {
        geometry::Prototypes prototypes;
        const double gathered = seconds([&]() {
            prototypes = geometry::gather(*scene.scene, {});
        });
        const std::vector<kernel::geometry::Ray> straight = coherent(scene.low, scene.high, side);
        const std::vector<kernel::geometry::Ray> scattered = incoherent(scene.low, scene.high, side * side, kRaySeed);
        for (const cpu::Isa isa : isas) {
            device::CpuDevice device(0, isa);
            accel::Assembly assembly;
            const double built = seconds([&]() {
                assembly = accel::assemble(device, prototypes);
            });
            const view::Tracing tracing(device, prototypes, assembly);
            const auto [straightRate, straightMet] = rate(device, tracing, straight, repeats);
            const auto [scatteredRate, scatteredMet] = rate(device, tracing, scattered, repeats);
            const std::size_t primitives = primitivesOf(prototypes);
            std::cout << "| " << scene.name << " | " << device::isaName(isa) << " | " << primitives << " | " << fixed(gathered * kMilliseconds, 1) << " | "
                      << fixed(built * kMilliseconds, 1) << " | " << fixed(static_cast<double>(bytesOf(assembly)) / static_cast<double>(primitives), 1) << " | "
                      << fixed(straightRate, 2) << " | " << fixed(straightMet, 1) << " | " << fixed(scatteredRate, 2) << " | " << fixed(scatteredMet, 1)
                      << " |\n";
        }
    }
    std::cout << "\n| lit scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | program % | "
                 "texture % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    lit("lit room", *litRoom(scale, pixels, samples), isas, pixels, samples, repeats);
    // the textured room's image is written where the system keeps temporary files
    const std::string image = (boost::filesystem::temp_directory_path() / "moya_bench_image.exr").string();
    lit("textured room", *texturedRoom(scale, pixels, samples, image), isas, pixels, samples, repeats);
    std::cout << "\n| outputs | isa | Msamples/s | rate of the lit room % | coverage % | deep % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|\n";
    for (const cpu::Isa isa : isas) {
        device::CpuDevice device(0, isa);
        outputs(device, device::isaName(isa), *litRoom(scale, pixels, samples), *outputRoom(scale, pixels, samples),
            static_cast<double>(pixels) * pixels * samples, repeats);
    }
    std::cout << "\n| media scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | tracking % | "
                 "grid % | program % | hair % |\n";
    std::cout << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    // the fog room's grid is written where the system keeps temporary files
    const std::string grid = (boost::filesystem::temp_directory_path() / "moya_bench_fog.vdb").string();
    media("fog room", *fogRoom(scale, pixels, samples, grid), isas, pixels, samples, repeats);
    media("subsurface room", *subsurfaceRoom(scale, pixels, samples), isas, pixels, samples, repeats);
    media("hair lock", *hairLock(scale, pixels, samples), isas, pixels, samples, repeats);
#ifdef V3D_MOYA_BENCH_OSL
    oslRooms(isas, scale, pixels, samples, repeats);
#else
    std::cout << "\nThis build has no OSL, so no OSL room is timed.\n";
#endif
    std::cout << "\n| interactive | isa | edit | geometry ms | surfaces ms | volumes ms | textures ms | lights ms | filter ms | film ms | rebuilt | "
                 "first picture ms |\n";
    std::cout << "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|\n";
    for (const cpu::Isa isa : isas) {
        device::CpuDevice device(0, isa);
        interactive(device, device::isaName(isa), [scale, pixels, samples] { return paintedRoom(scale, pixels, samples); });
    }
    sampled(isas, quick, repeats);
    stages(scale, pixels, samples, repeats);
    gpu(scale, side, pixels, samples, repeats);
    return EXIT_SUCCESS;
}

/** Runs the command line, and prints what stops it. Gives the program's exit code. **/
int guarded(int argc, char * argv[]) {
    // the option parser reports an error by throwing, and so does a failed allocation. An
    // exception leaving main aborts with no message, so each is written to stderr here
    try {
        return run(argc, argv);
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

};  // namespace

};  // namespace v3d::moya::bench

int main(int argc, char * argv[]) {
    // everything the run made is destroyed by now, and its files are closed
    v3d::moya::endProcess(v3d::moya::bench::guarded(argc, argv));
}
