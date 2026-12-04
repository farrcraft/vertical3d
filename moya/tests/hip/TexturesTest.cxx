/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuTextures.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/libmoya/device/gpu/GpuTextures.h>
#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/surface/TextureFootprint.h>
#include <moya/libmoya/kernel/texture/Address.h>
#include <moya/libmoya/kernel/texture/Filtering.h>
#include <moya/libmoya/kernel/texture/Lookup.h>
#include <moya/libmoya/kernel/texture/Sampling.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Textures.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <random>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "Hip.h"
#include "Lookups.h"

namespace v3d::moya::tracing::hip {
namespace {

namespace kt = v3d::moya::kernel::texture;
namespace texture = v3d::moya::texture;

/** The most runs a case's lookups take before the case gives up. **/
constexpr std::uint32_t kMostRuns = 1000;

/** What the GPU read for each lookup, its runs, the pages it loaded and how often it halved. **/
struct Looked {
    std::vector<glm::vec4> read;
    std::uint32_t runs { 0 };
    std::uint32_t loaded { 0 };
    std::uint32_t halved { 0 };
};

/**
 * A case's textures: pictures written to a directory of their own, made into textures, and opened
 * twice under the same options. The host's copy is read by the CPU's access, and the GPU's by the
 * HIP device's.
 **/
class Made {
 public:
    Made(const std::string & name, const std::vector<std::pair<std::uint32_t, std::uint32_t>> & sizes, std::size_t memory) :
        directory_(boost::filesystem::temp_directory_path() / name), gpu_(opened(host_)) {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory_, ignored);
        boost::filesystem::create_directories(directory_);
        std::vector<texture::Request> requests;
        requests.reserve(sizes.size());
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            requests.push_back(picture(directory_, "picture" + std::to_string(i), sizes[i].first, sizes[i].second));
        }
        texture::Options options;
        options.directory = (directory_ / "made").string();
        options.memory = memory;
        const auto logger = boost::make_shared<v3d::log::Logger>();
        onHost_ = std::make_unique<texture::Textures>(host_, requests, options, config_, logger);
        onGpu_ = std::make_unique<texture::Textures>(*gpu_, requests, options, config_, logger);
    }

    Made(const Made &) = delete;
    Made & operator=(const Made &) = delete;

    ~Made() {
        onGpu_.reset();
        onHost_.reset();
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory_, ignored);
    }

    device::gpu::HipDevice & gpu() {
        return *gpu_;
    }

    device::cpu::Textures cpu() const {
        return device::cpuTextures(*onHost_);
    }

    const texture::Textures & onGpu() const {
        return *onGpu_;
    }

 private:
    /** Writes a scanline EXR file of one float channel, Y. **/
    static void writeY(const std::string & path, std::uint32_t width, std::uint32_t height, std::vector<float> values) {
        Imf::Header header(static_cast<int>(width), static_cast<int>(height));
        header.channels().insert("Y", Imf::Channel(Imf::FLOAT));
        Imf::FrameBuffer buffer;
        buffer.insert("Y", Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(values.data()), sizeof(float), sizeof(float) * width));
        Imf::OutputFile file(path.c_str(), header);
        file.setFrameBuffer(buffer);
        file.writePixels(static_cast<int>(height));
    }

    /** A picture of a size whose texels all differ, written as an EXR file in a directory. **/
    static texture::Request picture(const boost::filesystem::path & directory, const std::string & name, std::uint32_t width, std::uint32_t height) {
        std::vector<float> values(static_cast<std::size_t>(width) * height);
        for (std::size_t i = 0; i < values.size(); ++i) {
            values[i] = static_cast<float>(i) / static_cast<float>(values.size());
        }
        const std::string path = (directory / (name + ".exr")).string();
        writeY(path, width, height, values);
        return texture::Request { .file = path, .colourSpace = "", .colour = false };
    }

    boost::filesystem::path directory_;
    device::CpuDevice host_ { 1 };
    boost::shared_ptr<device::gpu::HipDevice> gpu_;
    const v3d::moya::colour::Config config_;
    std::unique_ptr<texture::Textures> onHost_;
    std::unique_ptr<texture::Textures> onGpu_;
};

/**
 * Lookups of an image at places drawn over and past it, each footprint width in turn, a tenth
 * of them closest and the rest linear, under the address modes given.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the image, then how many lookups
std::vector<Lookup> drawn(std::uint32_t image, std::uint32_t count, const std::vector<float> & widths, kt::Address s, kt::Address t, std::uint32_t seed) {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run checks the same lookups
    std::mt19937 random(seed);
    std::uniform_real_distribution<float> place(-0.3F, 1.3F);
    std::vector<Lookup> out;
    for (std::uint32_t i = 0; i < count; ++i) {
        const float width = widths[i % widths.size()];
        out.push_back(Lookup { .image = image,
            .uv = glm::vec2 { place(random), place(random) },
            .footprint = v3d::moya::kernel::surface::TextureFootprint { .major = glm::vec2 { width, width * 0.5F }, .minor = glm::vec2 { -width * 0.1F, width * 0.2F } },
            .sampling = kt::Sampling { .s = s, .t = t, .filtering = i % 10U == 0U ? kt::Filtering::Closest : kt::Filtering::Linear } });
    }
    return out;
}

/**
 * Makes every lookup on the GPU. Each run makes the lookups still to be read, and a lookup that
 * missed is made again after its pages are loaded. When a run reads none of its lookups and its
 * requests did not fit, the next runs make half as many lookups at a time.
 **/
Looked looked(device::gpu::HipDevice & gpu, const device::gpu::Code & code, device::gpu::GpuTextures & held, const std::vector<Lookup> & lookups) {
    const boost::shared_ptr<device::Buffer> sent = device::uploaded(gpu, lookups);
    const boost::shared_ptr<device::Buffer> read = gpu.allocate(lookups.size() * sizeof(glm::vec4));
    const boost::shared_ptr<device::Buffer> missed = gpu.allocate(lookups.size() * sizeof(std::uint32_t));
    std::vector<std::uint32_t> left(lookups.size());
    std::iota(left.begin(), left.end(), 0U);
    std::size_t group = left.size();
    Looked out;
    std::vector<std::uint32_t> flags(lookups.size());
    while (!left.empty() && out.runs < kMostRuns) {
        const std::vector<std::uint32_t> running(left.begin(), left.begin() + static_cast<std::ptrdiff_t>(std::min(group, left.size())));
        const boost::shared_ptr<device::Buffer> items = device::uploaded(gpu, running);
        const Lookups params { .textures = held.view(),
            .lookups = device::view<Lookup>(*sent),
            .items = device::view<std::uint32_t>(*items),
            .read = device::view<glm::vec4>(*read),
            .missed = device::view<std::uint32_t>(*missed) };
        gpu.launch(code, "moya_lookups", glm::uvec2 { static_cast<std::uint32_t>(running.size()), 1 }, params);
        ++out.runs;
        gpu.download(*missed, flags.data(), flags.size() * sizeof(std::uint32_t));
        std::vector<std::uint32_t> again;
        for (const std::uint32_t index : running) {
            if (flags[index] != 0U) {
                again.push_back(index);
            }
        }
        const device::gpu::GpuTextures::Loaded loaded = held.load();
        out.loaded += loaded.pages;
        if (again.size() == running.size() && loaded.left > 0U && group > 1U) {
            group /= 2U;
            ++out.halved;
        }
        again.insert(again.end(), left.begin() + static_cast<std::ptrdiff_t>(running.size()), left.end());
        left = again;
    }
    BOOST_TEST_REQUIRE(left.empty(), left.size() << " lookups still missed after " << out.runs << " runs");
    out.read.resize(lookups.size());
    gpu.download(*read, out.read.data(), out.read.size() * sizeof(glm::vec4));
    return out;
}

/** How many lookups the GPU read otherwise than the CPU. **/
std::size_t apart(const device::cpu::Textures & cpu, const std::vector<Lookup> & lookups, const std::vector<glm::vec4> & gpu) {
    std::size_t out = 0;
    for (std::size_t i = 0; i < lookups.size(); ++i) {
        const Lookup & lookup = lookups[i];
        const glm::vec4 want = kt::lookup(cpu, lookup.image, lookup.uv, lookup.footprint, lookup.sampling, glm::vec4 { -1.0F });
        if (want != gpu[i]) {
            BOOST_TEST_MESSAGE("lookup " << i << " at " << lookup.uv.x << ", " << lookup.uv.y << " read " << gpu[i].x << " for " << want.x);
            ++out;
        }
    }
    return out;
}

// every lookup through the HIP device's pages reads the texels the CPU's access reads, over two
// textures whose levels end part way through a page. The first run misses every page and the
// second reads them all.
BOOST_AUTO_TEST_CASE(moya_hip_textures_read_what_the_cpu_reads_test) {
    Made made("v3d_hip_textures_read", { { 150, 150 }, { 100, 70 } }, texture::kDefaultMemory);
    const boost::shared_ptr<const device::gpu::Code> code = made.gpu().load(codeObjects(V3D_MOYA_HIP_LOOKUPS)).value();
    device::gpu::GpuTextures held(made.gpu(), made.onGpu());
    BOOST_TEST(held.slots() == held.pages());

    const std::vector<float> widths { 0.0F, 0.004F, 0.03F, 0.2F };
    std::vector<Lookup> lookups = drawn(0, 400, widths, kt::Address::Mirror, kt::Address::Periodic, 7);
    const std::vector<Lookup> other = drawn(1, 400, widths, kt::Address::Clamp, kt::Address::Constant, 11);
    lookups.insert(lookups.end(), other.begin(), other.end());
    lookups.push_back(Lookup { .image = 9, .uv = glm::vec2 { 0.5F } });

    const Looked gpu = looked(made.gpu(), *code, held, lookups);
    BOOST_TEST(gpu.runs == 2U);
    BOOST_TEST(gpu.loaded > 2U);
    BOOST_TEST(gpu.loaded <= held.pages());
    BOOST_TEST(apart(made.cpu(), lookups, gpu.read) == 0U);
    BOOST_TEST((gpu.read.back() == glm::vec4 { -1.0F }));
    BOOST_TEST(made.onGpu().cache().failures().empty());
}

// a pool far smaller than the texture it reads still gives every lookup the CPU's texels. Pages
// read longest ago make room for those requested, and a run whose requests do not fit makes fewer
// lookups at a time
BOOST_AUTO_TEST_CASE(moya_hip_textures_a_small_pool_reads_what_the_cpu_reads_test) {
    constexpr std::uint32_t kSlots = 24;
    Made made("v3d_hip_textures_small", { { 576, 576 } }, std::size_t { kSlots } * device::gpu::stages::kPageTexels * sizeof(glm::vec4));
    const boost::shared_ptr<const device::gpu::Code> code = made.gpu().load(codeObjects(V3D_MOYA_HIP_LOOKUPS)).value();
    device::gpu::GpuTextures held(made.gpu(), made.onGpu());
    BOOST_TEST(held.slots() == kSlots);
    BOOST_TEST(held.pages() > 4U * kSlots);

    const std::vector<Lookup> lookups = drawn(0, 2000, { 0.0F, 0.001F, 0.01F }, kt::Address::Periodic, kt::Address::Mirror, 5);
    const Looked gpu = looked(made.gpu(), *code, held, lookups);
    BOOST_TEST(gpu.loaded > 2U * kSlots);
    BOOST_TEST(gpu.halved > 0U);
    BOOST_TEST(apart(made.cpu(), lookups, gpu.read) == 0U);
    BOOST_TEST(made.onGpu().cache().failures().empty());
}

};  // namespace
};  // namespace v3d::moya::tracing::hip
