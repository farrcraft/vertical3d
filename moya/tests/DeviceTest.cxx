/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/GpuChoice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Instance.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/Launch.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/libmoya/view/Tracing.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

typedef v3d::moya::device::CpuDevice CpuDevice;
typedef v3d::moya::device::Device Device;

/** A count of how often each pixel ran, one per pixel in rows. **/
struct Counts {
    v3d::moya::kernel::Array<std::uint32_t> counts;
    std::uint32_t width;
};

/** A hash of each pixel's own coordinates, written to that pixel alone. **/
struct Hashes {
    v3d::moya::kernel::Array<std::uint32_t> hashes;
    std::uint32_t width;
};

/**
 * A buffer one byte past the start of an aligned one, as a device that broke the alignment would
 * give.
 **/
class Misaligned final : public v3d::moya::device::Buffer {
 public:
    explicit Misaligned(boost::shared_ptr<v3d::moya::device::Buffer> aligned) : aligned_(std::move(aligned)) {
    }

    std::size_t bytes() const override {
        return aligned_->bytes() - 1;
    }

    void * address() const override {
        return static_cast<std::byte *>(aligned_->address()) + 1;
    }

 private:
    boost::shared_ptr<v3d::moya::device::Buffer> aligned_;
};

/** One triangle across the origin, facing along z, in the world. **/
v3d::moya::geometry::Prototypes triangle() {
    namespace geometry = v3d::moya::geometry;
    geometry::Prototypes prototypes;
    prototypes.points = { glm::vec3 { -1.0F, -1.0F, 0.0F }, glm::vec3 { 1.0F, -1.0F, 0.0F }, glm::vec3 { 0.0F, 1.0F, 0.0F } };
    prototypes.faces = { 0 };
    prototypes.geometries.push_back(geometry::Geometry { .first = 0, .count = 1, .points = { .first = 0, .count = 3 } });
    prototypes.instances.push_back(geometry::Instance { .id = 7, .visibility = v3d::moya::kernel::geometry::kEveryRay });
    prototypes.world.instances.push_back(0);
    return prototypes;
}

/** Traces two rays down z, one through the triangle and one past it, through a device's work. **/
std::vector<v3d::moya::kernel::geometry::Hit> traced(Device & device, const v3d::moya::device::Traversal & traversal) {
    namespace kg = v3d::moya::kernel::geometry;
    kg::Ray through;
    through.origin = glm::vec3 { 0.0F, 0.0F, 5.0F };
    through.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
    kg::Ray past = through;
    past.origin = glm::vec3 { 4.0F, 4.0F, 5.0F };
    const std::vector<kg::Ray> rays { through, past };
    const auto input = v3d::moya::device::uploaded(device, rays);
    const auto nearest = device.allocate(rays.size() * sizeof(kg::Hit));
    const auto any = device.allocate(rays.size() * sizeof(std::uint32_t));
    const v3d::moya::device::Work::RayInputs inputs { .rays = v3d::moya::device::view<kg::Ray>(*input),
        .nearest = v3d::moya::device::view<kg::Hit>(*nearest),
        .any = v3d::moya::device::view<std::uint32_t>(*any),
        .width = 2 };
    device.work()->trace(glm::uvec2 { 2, 1 }, inputs, traversal);
    std::vector<kg::Hit> out(rays.size());
    device.download(*nearest, out.data(), out.size() * sizeof(kg::Hit));
    return out;
}

void count(const Counts & params, v3d::moya::kernel::Item item) {
    params.counts[(item.y * params.width) + item.x] += 1;
}

void hash(const Hashes & params, v3d::moya::kernel::Item item) {
    std::uint32_t mixed = (item.x * 0x9E3779B1U) ^ (item.y + 0x7F4A7C15U);
    mixed ^= mixed >> 16;
    mixed *= 0x85EBCA6BU;
    mixed ^= mixed >> 13;
    params.hashes[(item.y * params.width) + item.x] = mixed;
}

/** How often a launch over an image of the given size runs each of its pixels. **/
std::vector<std::uint32_t> counted(CpuDevice & device, std::uint32_t width, std::uint32_t height) {
    const std::vector<std::uint32_t> zeros(static_cast<std::size_t>(width) * height, 0U);
    auto buffer = device.allocate(zeros.size() * sizeof(std::uint32_t));
    device.upload(*buffer, zeros.data(), zeros.size() * sizeof(std::uint32_t));
    device.launch(width, height, Counts { v3d::moya::device::view<std::uint32_t>(*buffer), width }, &count);
    std::vector<std::uint32_t> out(zeros.size());
    device.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
    return out;
}

/** The hash image of the given size, launched on the device. **/
std::vector<std::uint32_t> hashed(CpuDevice & device, std::uint32_t width, std::uint32_t height) {
    auto buffer = device.allocate(static_cast<std::size_t>(width) * height * sizeof(std::uint32_t));
    device.launch(width, height, Hashes { v3d::moya::device::view<std::uint32_t>(*buffer), width }, &hash);
    std::vector<std::uint32_t> out(static_cast<std::size_t>(width) * height);
    device.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
    return out;
}

// an image whose sides are not multiples of a tile has partial tiles at its right and bottom
BOOST_AUTO_TEST_CASE(moya_device_a_launch_runs_every_pixel_once_test) {
    CpuDevice device;
    for (const auto & [width, height] : std::vector<std::pair<std::uint32_t, std::uint32_t>> { { 67, 45 }, { 1, 1 }, { 32, 32 }, { 33, 1 } }) {
        const auto counts = counted(device, width, height);
        BOOST_TEST_CONTEXT(width << " by " << height) {
            for (const std::uint32_t runs : counts) {
                BOOST_TEST(runs == 1U);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(moya_device_an_image_with_no_pixels_runs_nothing_test) {
    CpuDevice device;
    auto buffer = device.allocate(sizeof(std::uint32_t));
    const std::uint32_t zero = 0;
    device.upload(*buffer, &zero, sizeof(zero));
    const Counts params { v3d::moya::device::view<std::uint32_t>(*buffer), 0 };
    device.launch(0, 5, params, &count);
    device.launch(5, 0, params, &count);
    std::uint32_t out = 1;
    device.download(*buffer, &out, sizeof(out));
    BOOST_TEST(out == 0U);
}

/**
 * How often a launch over an image of the given size runs each of its pixels when it may stop,
 * with whether every pixel ran.
 **/
std::pair<std::vector<std::uint32_t>, bool> stoppable(CpuDevice & device, std::uint32_t width, std::uint32_t height, const std::function<bool()> & stop) {
    const std::vector<std::uint32_t> zeros(static_cast<std::size_t>(width) * height, 0U);
    auto buffer = device.allocate(zeros.size() * sizeof(std::uint32_t));
    device.upload(*buffer, zeros.data(), zeros.size() * sizeof(std::uint32_t));
    const bool ran = device.launch(width, height, Counts { v3d::moya::device::view<std::uint32_t>(*buffer), width }, &count, stop);
    std::vector<std::uint32_t> out(zeros.size());
    device.download(*buffer, out.data(), out.size() * sizeof(std::uint32_t));
    return { out, ran };
}

// a launch whose stop never answers true runs every pixel once, and says so
BOOST_AUTO_TEST_CASE(moya_device_a_launch_that_is_not_stopped_runs_every_pixel_test) {
    CpuDevice device;
    const auto [counts, ran] = stoppable(device, 67, 45, [] { return false; });
    BOOST_TEST(ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 1U);
    }
}

// a launch stopped at its start runs no tile
BOOST_AUTO_TEST_CASE(moya_device_a_launch_stopped_at_its_start_runs_no_tile_test) {
    CpuDevice device;
    const auto [counts, ran] = stoppable(device, 67, 45, [] { return true; });
    BOOST_TEST(!ran);
    for (const std::uint32_t runs : counts) {
        BOOST_TEST(runs == 0U);
    }
}

// a launch on one thread stopped at its third tile runs the two before it whole, and no pixel of
// any other
BOOST_AUTO_TEST_CASE(moya_device_a_launch_stops_between_tiles_test) {
    CpuDevice device(1);
    std::atomic<std::uint32_t> asked { 0 };
    const auto [counts, ran] = stoppable(device, 96, 64, [&] { return ++asked == 3U; });
    BOOST_TEST(!ran);
    std::size_t runs = 0;
    for (const std::uint32_t each : counts) {
        BOOST_TEST(each <= 1U);
        runs += each;
    }
    BOOST_TEST(runs == 2U * CpuDevice::kTile * CpuDevice::kTile);
    // each tile ran whole or not at all
    for (std::uint32_t tile = 0; tile < 6U; ++tile) {
        const std::uint32_t left = (tile % 3U) * CpuDevice::kTile;
        const std::uint32_t top = (tile / 3U) * CpuDevice::kTile;
        const std::uint32_t first = counts[(static_cast<std::size_t>(top) * 96U) + left];
        for (std::uint32_t y = top; y < top + CpuDevice::kTile; ++y) {
            for (std::uint32_t x = left; x < left + CpuDevice::kTile; ++x) {
                BOOST_TEST(counts[(static_cast<std::size_t>(y) * 96U) + x] == first);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(moya_device_one_thread_and_every_thread_give_one_picture_test) {
    CpuDevice one(1);
    CpuDevice every;
    BOOST_TEST(one.threads() == 1U);
    const auto alone = hashed(one, 131, 77);
    const auto together = hashed(every, 131, 77);
    BOOST_TEST(alone == together, boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(moya_device_a_buffer_returns_what_was_copied_in_test) {
    CpuDevice device;
    const std::vector<float> in { 1.0F, -2.5F, 3.25F };
    auto buffer = device.allocate(in.size() * sizeof(float));
    BOOST_TEST(buffer->bytes() == in.size() * sizeof(float));
    device.upload(*buffer, in.data(), in.size() * sizeof(float));
    std::vector<float> out(in.size());
    device.download(*buffer, out.data(), out.size() * sizeof(float));
    BOOST_TEST(out == in, boost::test_tools::per_element());
    BOOST_TEST(v3d::moya::device::view<float>(*buffer).size == 3U);
}

BOOST_AUTO_TEST_CASE(moya_device_a_copy_larger_than_its_buffer_is_refused_test) {
    CpuDevice device;
    auto buffer = device.allocate(4);
    const std::vector<std::uint8_t> bytes(8, 0);
    std::vector<std::uint8_t> out(8, 0);
    BOOST_CHECK_THROW(device.upload(*buffer, bytes.data(), bytes.size()), std::out_of_range);
    BOOST_CHECK_THROW(device.download(*buffer, out.data(), out.size()), std::out_of_range);
}

// every buffer, of whatever size, starts at an address aligned to a buffer's alignment, so a view
// of a hierarchy's 32-byte aligned nodes is never misaligned
BOOST_AUTO_TEST_CASE(moya_device_every_buffer_is_aligned_for_kernel_code_test) {
    CpuDevice device;
    std::vector<boost::shared_ptr<v3d::moya::device::Buffer>> buffers;
    std::size_t misaligned = 0;
    for (std::size_t bytes = 1; bytes <= 256; ++bytes) {
        buffers.push_back(device.allocate(bytes));
        if (reinterpret_cast<std::uintptr_t>(buffers.back()->address()) % v3d::moya::device::Buffer::kAlignment != 0) {
            ++misaligned;
        }
    }
    BOOST_TEST(misaligned == 0U);
}

/**
 * A view of a buffer whose address is not aligned for kernel code is refused, rather than handing
 * kernel code a misaligned array.
 *
 * Covers the base: fcbca238 added the check to device::view(). Checked by removing its throw,
 * which fails this case.
 **/
BOOST_AUTO_TEST_CASE(moya_device_a_view_of_a_misaligned_buffer_is_refused_test) {
    CpuDevice device;
    const Misaligned buffer(device.allocate((sizeof(float) * 4) + 1));
    BOOST_CHECK_THROW(v3d::moya::device::view<float>(buffer), std::invalid_argument);
}

// host work runs on the CPU, so a CPU device is its own host
BOOST_AUTO_TEST_CASE(moya_device_the_cpu_runs_its_own_host_work_test) {
    CpuDevice cpu;
    Device & device = cpu;
    BOOST_TEST(&device.host() == &cpu);
}

// a CPU device whose library loads can run kernel code, and its work says so before any call
BOOST_AUTO_TEST_CASE(moya_device_a_work_is_ready_where_its_library_loads_test) {
    CpuDevice cpu;
    Device & device = cpu;
    BOOST_TEST(device.work()->ready().has_value());
}

// a work counts nothing until asked, and then counts from zero
BOOST_AUTO_TEST_CASE(moya_device_a_work_counts_only_once_asked_test) {
    CpuDevice cpu;
    Device & device = cpu;
    const boost::shared_ptr<v3d::moya::device::Work> work = device.work();
    BOOST_TEST(!work->counts().has_value());
    work->count(glm::uvec2 { 4, 3 });
    BOOST_TEST(work->counts().has_value());
    // a count of one stands in for none, so a work that counted nothing fails each check
    const v3d::moya::device::Work::Counts counts = work->counts().value_or(v3d::moya::device::Work::Counts { .nearest = 1, .any = 1, .traversal = 1.0 });
    BOOST_TEST(counts.nearest == 0U);
    BOOST_TEST(counts.any == 0U);
    BOOST_TEST(counts.traversal == 0.0);
}

// rays traced through a device's work meet the same triangle through the hierarchy as through
// the brute-force traversal, and the device builds both from host structures alone
BOOST_AUTO_TEST_CASE(moya_device_a_work_traces_through_either_traversal_test) {
    CpuDevice cpu;
    Device & device = cpu;
    const v3d::moya::geometry::Prototypes prototypes = triangle();
    const v3d::moya::view::Tracing hierarchy(device, prototypes, v3d::moya::view::Tracer::Hierarchy, 0.0F);
    const v3d::moya::view::Tracing bruteForce(device, prototypes, v3d::moya::view::Tracer::BruteForce, 0.0F);
    const std::vector<v3d::moya::kernel::geometry::Hit> through = traced(device, hierarchy.traversal());
    const std::vector<v3d::moya::kernel::geometry::Hit> oracle = traced(device, bruteForce.traversal());
    BOOST_TEST(through[0].found());
    BOOST_TEST(through[0].distance == 5.0F);
    BOOST_TEST(oracle[0].found());
    BOOST_TEST(oracle[0].distance == 5.0F);
    BOOST_TEST(!through[1].found());
    BOOST_TEST(!oracle[1].found());
}

// the CPU runs the integrator only through the hierarchy, which its libraries define
BOOST_AUTO_TEST_CASE(moya_device_the_cpu_integrates_only_through_the_hierarchy_test) {
    CpuDevice cpu;
    Device & device = cpu;
    const v3d::moya::geometry::Prototypes prototypes = triangle();
    const v3d::moya::view::Tracing bruteForce(device, prototypes, v3d::moya::view::Tracer::BruteForce, 0.0F);
    const v3d::moya::texture::Textures textures(device, {}, v3d::moya::texture::Options {}, v3d::moya::colour::Config(),
        boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK_THROW(device.work()->paths(glm::uvec2 { 1, 1 }, v3d::moya::kernel::integrate::PathInputs {}, bruteForce.traversal(), textures, nullptr, {}),
        std::logic_error);
}

// a HIP device whose library is missing is not opened, and the failure names the file, so the CPU
// renders and the log says why
BOOST_AUTO_TEST_CASE(moya_device_a_hip_device_without_its_library_says_why_test) {
    CpuDevice cpu;
    const boost::filesystem::path missing = boost::filesystem::path("no such directory") / "moya_hip.dll";
    const auto device = v3d::moya::device::gpu::HipDevice::open(cpu, missing);
    BOOST_REQUIRE(!device.has_value());
    BOOST_TEST(device.error().reason.find(missing.string()) != std::string::npos, device.error().reason);
}

// a CUDA device whose library is missing is not opened, and the failure names the file
BOOST_AUTO_TEST_CASE(moya_device_a_cuda_device_without_its_library_says_why_test) {
    CpuDevice cpu;
    const boost::filesystem::path missing = boost::filesystem::path("no such directory") / "moya_cuda.dll";
    const auto device = v3d::moya::device::gpu::CudaDevice::open(cpu, missing);
    BOOST_REQUIRE(!device.has_value());
    BOOST_TEST(device.error().reason.find(missing.string()) != std::string::npos, device.error().reason);
    BOOST_TEST(device.error().reason.find("the CUDA library") != std::string::npos, device.error().reason);
}

// a device is named cpu or gpu, and no other name is one
BOOST_AUTO_TEST_CASE(moya_device_kinds_are_named_cpu_and_gpu_test) {
    using v3d::moya::device::Kind;
    BOOST_TEST((v3d::moya::device::kindNamed("cpu") == Kind::Cpu));
    BOOST_TEST((v3d::moya::device::kindNamed("gpu") == Kind::Gpu));
    for (const char * const other : { "", "CPU", "hip", "gpu " }) {
        BOOST_TEST(!v3d::moya::device::kindNamed(other).has_value(), other);
    }
    for (const Kind kind : { Kind::Cpu, Kind::Gpu }) {
        BOOST_TEST((v3d::moya::device::kindNamed(v3d::moya::device::nameOf(kind)) == kind));
    }
}

// the CPU renders what asks for it. A GPU that does not open is tried once, the CPU renders what
// asks for the GPU, and the devices say why
BOOST_AUTO_TEST_CASE(moya_device_devices_give_the_cpu_when_no_gpu_opens_test) {
    using v3d::moya::device::Kind;
    const boost::filesystem::path missing = boost::filesystem::path("no such directory") / "moya_hip.dll";
    v3d::moya::device::Devices devices(v3d::moya::device::Choosing { .hip = missing });
    BOOST_TEST(&devices.chosen(Kind::Cpu) == static_cast<v3d::moya::device::Device *>(&devices.cpu()));
    // nothing has asked for the GPU, so nothing has failed
    BOOST_TEST(!devices.unopened().has_value());

    BOOST_TEST(&devices.chosen(Kind::Gpu) == static_cast<v3d::moya::device::Device *>(&devices.cpu()));
    const std::optional<v3d::type::Failure> unopened = devices.unopened();
    const std::string reason = unopened ? unopened->reason : std::string();
    BOOST_TEST(reason.find(missing.string()) != std::string::npos, reason);
    BOOST_TEST(devices.chosen(Kind::Gpu).name() == "CPU");
    BOOST_TEST(devices.unopened().has_value());
}

// a GPU is named by its back end, with an optional index after a colon, and no other name is one
BOOST_AUTO_TEST_CASE(moya_device_gpus_are_named_by_back_end_and_index_test) {
    using v3d::moya::device::Backend;
    using v3d::moya::device::GpuChoice;
    using v3d::moya::device::gpuNamed;
    BOOST_TEST((gpuNamed("cuda") == GpuChoice { .backend = Backend::Cuda, .index = 0 }));
    BOOST_TEST((gpuNamed("hip") == GpuChoice { .backend = Backend::Hip, .index = 0 }));
    BOOST_TEST((gpuNamed("cuda:1") == GpuChoice { .backend = Backend::Cuda, .index = 1 }));
    BOOST_TEST((gpuNamed("hip:12") == GpuChoice { .backend = Backend::Hip, .index = 12 }));
    for (const char * const other : { "", "gpu", "CUDA", "cuda:", "cuda:x", "cuda:1x", "cuda:-1", "hip:1:2", "optix", ":1", "cuda 1" }) {
        BOOST_TEST(!gpuNamed(other).has_value(), other);
    }
    for (const GpuChoice choice : { GpuChoice { .backend = Backend::Cuda, .index = 3 }, GpuChoice { .backend = Backend::Hip, .index = 0 } }) {
        BOOST_TEST((gpuNamed(v3d::moya::device::nameOf(choice)) == choice));
    }
}

/** Why the devices given a choosing open no GPU, once a render has asked for it. **/
std::string unopenedWith(const v3d::moya::device::Choosing & choosing) {
    v3d::moya::device::Devices devices(choosing);
    BOOST_TEST(devices.chosen(v3d::moya::device::Kind::Gpu).name() == "CPU");
    const std::optional<v3d::type::Failure> unopened = devices.unopened();
    return unopened ? unopened->reason : std::string();
}

// a choice of a back end the build lacks, or of no GPU at all, renders on the CPU and says why. A
// build without a back end says so. With no choice the CUDA library is tried before the HIP one,
// and the devices give each library's reason
BOOST_AUTO_TEST_CASE(moya_device_devices_say_why_the_chosen_gpu_does_not_open_test) {
    using v3d::moya::device::Choosing;
    const boost::filesystem::path cuda = boost::filesystem::path("no such directory") / "moya_cuda.dll";
    const boost::filesystem::path hip = boost::filesystem::path("no such directory") / "moya_hip.dll";

    std::string reason = unopenedWith(Choosing { .gpu = "cuda:1", .hip = hip });
    BOOST_TEST(reason == "cuda:1 is chosen, and this build has no CUDA back end", reason);
    reason = unopenedWith(Choosing { .gpu = "hip", .cuda = cuda });
    BOOST_TEST(reason == "hip:0 is chosen, and this build has no HIP back end", reason);
    reason = unopenedWith(Choosing { .gpu = "radeon", .cuda = cuda, .hip = hip });
    BOOST_TEST(reason.starts_with("\"radeon\" names no GPU"), reason);
    reason = unopenedWith(Choosing {});
    BOOST_TEST(reason == "this build has no GPU back end", reason);

    // the chosen back end alone is tried
    reason = unopenedWith(Choosing { .gpu = "hip", .cuda = cuda, .hip = hip });
    BOOST_TEST(reason.find(hip.string()) != std::string::npos, reason);
    BOOST_TEST(reason.find(cuda.string()) == std::string::npos, reason);

    reason = unopenedWith(Choosing { .cuda = cuda, .hip = hip });
    BOOST_TEST(reason.find(cuda.string()) < reason.find(hip.string()), reason);
    BOOST_TEST(reason.find(hip.string()) != std::string::npos, reason);
}

};  // namespace
