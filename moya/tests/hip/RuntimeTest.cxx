/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/device/Choosing.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/gpu/HipDevice.h>
#include <moya/tests/hip/support/Hip.h>

#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/filesystem/fstream.hpp>
#include <boost/test/unit_test.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace v3d::moya::tracing::hip {
namespace {

using device::gpu::HipDevice;

/** The list of runtimes a build tree's HIP library reads, beside the library. **/
constexpr const char * kList = "moya_hip_runtimes.txt";

/** A runtime no machine has. **/
constexpr const char * kMissing = "moya_no_such_runtime.dll";

/**
 * A copy of the HIP library with a list of runtimes of its own, in a directory beside the suite
 * that is deleted with this. The device's code objects are linked there, or copied where the
 * file system links nothing.
 **/
class Copied {
 public:
    explicit Copied(const std::vector<std::string> & runtimes) :
        directory_(device::gpu::HipDevice::inRuntimeDirectory().parent_path() / boost::filesystem::unique_path("runtimes-%%%%%%%%")) {
        const boost::filesystem::path from = HipDevice::inRuntimeDirectory();
        boost::filesystem::create_directory(directory_);
        boost::filesystem::copy_file(from, library());
        for (const boost::filesystem::directory_entry & each : boost::filesystem::directory_iterator(from.parent_path())) {
            const std::string name = each.path().filename().string();
            if (name.starts_with("moya_hip_gfx") && name.ends_with(".hsaco")) {
                boost::system::error_code refused;
                boost::filesystem::create_hard_link(each.path(), directory_ / name, refused);
                if (refused) {
                    boost::filesystem::copy_file(each.path(), directory_ / name);
                }
            }
        }
        boost::filesystem::ofstream stream(directory_ / kList);
        for (const std::string & runtime : runtimes) {
            stream << runtime << '\n';
        }
    }

    Copied(const Copied &) = delete;
    Copied & operator=(const Copied &) = delete;
    Copied(Copied &&) = delete;
    Copied & operator=(Copied &&) = delete;

    ~Copied() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory_, ignored);
    }

    boost::filesystem::path library() const {
        return directory_ / HipDevice::inRuntimeDirectory().filename();
    }

 private:
    boost::filesystem::path directory_;
};

#ifdef _WIN32
/** An environment variable set for a scope, and given back what it held. **/
class Set {
 public:
    Set(const char * name, const std::string & value) : name_(name) {
        char * held = nullptr;
        std::size_t length = 0;
        if (_dupenv_s(&held, &length, name) == 0 && held != nullptr) {
            before_ = held;
            std::free(held);  // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
        }
        static_cast<void>(_putenv_s(name, value.c_str()));
    }

    Set(const Set &) = delete;
    Set & operator=(const Set &) = delete;
    Set(Set &&) = delete;
    Set & operator=(Set &&) = delete;

    ~Set() {
        static_cast<void>(_putenv_s(name_, before_.c_str()));
    }

 private:
    const char * name_;
    std::string before_;
};
#endif

/** The lines of a file. **/
std::vector<std::string> linesOf(const boost::filesystem::path & file) {
    std::vector<std::string> out;
    boost::filesystem::ifstream stream(file);
    for (std::string line; std::getline(stream, line);) {
        out.push_back(line);
    }
    return out;
}

/** Why the HIP library opens no GPU with only the runtimes given to choose from. **/
std::string refusalOf(const std::vector<std::string> & runtimes) {
    const Copied copied(runtimes);
    device::CpuDevice host(1);
    const auto opened = HipDevice::open(host, copied.library());
    return opened ? "a GPU opened, " + (*opened)->name() : opened.error().reason;
}

/** The runtimes the suite's own HIP library chooses from: its list's, or else a release's. **/
std::vector<std::string> usual() {
    const std::vector<std::string> listed = linesOf(HipDevice::inRuntimeDirectory().parent_path() / kList);
#ifdef _WIN32
    return listed.empty() ? std::vector<std::string> { "amdhip64_7.dll", "amdhip64_6.dll" } : listed;
#else
    return listed.empty() ? std::vector<std::string> { "libamdhip64.so.7" } : listed;
#endif
}

// a runtime that does not load and one that finds no GPU are each passed over for the next
BOOST_AUTO_TEST_CASE(moya_hip_a_runtime_that_does_not_serve_gives_way_to_the_next_test) {
    device::CpuDevice host(1);
    const std::string expected = opened(host)->name();
    std::vector<std::string> runtimes { kMissing, V3D_MOYA_HIP_NO_GPU, V3D_MOYA_HIP_OLD_RDNA3 };
    for (const std::string & each : usual()) {
        runtimes.push_back(each);
    }
    const Copied copied(runtimes);
    const auto device = HipDevice::open(host, copied.library());
    BOOST_REQUIRE_MESSAGE(device.has_value(), (device ? std::string() : device.error().reason));
    BOOST_TEST((*device)->name() == expected);
}

// each runtime tried is named with its own reason, in order
BOOST_AUTO_TEST_CASE(moya_hip_no_runtime_gives_each_reason_test) {
    const std::string reason = refusalOf({ kMissing, V3D_MOYA_HIP_NO_GPU });
    const std::size_t missing = reason.find(std::string(kMissing) + ": it does not load");
    const std::size_t empty = reason.find("it finds no GPU");
    BOOST_TEST(missing != std::string::npos, reason);
    BOOST_TEST(empty != std::string::npos, reason);
    BOOST_TEST(missing < empty, reason);
}

#ifdef _WIN32
// a name with no directory is looked for in the system's directory alone, so that a runtime on the
// search path, or beside the executable, is never taken for the driver's
BOOST_AUTO_TEST_CASE(moya_hip_a_bare_name_is_the_system_s_runtime_test) {
    const boost::filesystem::path stand(V3D_MOYA_HIP_NO_GPU);
    const boost::filesystem::path beside = executableDirectory() / stand.filename();
    BOOST_REQUIRE(boost::filesystem::exists(beside));
    const std::string reason = refusalOf({ stand.filename().string() });
    BOOST_TEST(reason.find("it does not load") != std::string::npos, reason);
}
#endif

// with no runtime a render asked of the GPU gets the CPU, and the devices say why
BOOST_AUTO_TEST_CASE(moya_hip_a_missing_runtime_renders_on_the_cpu_test) {
    const Copied copied({ kMissing });
    device::Devices devices(device::Choosing { .gpu = "hip", .hip = copied.library() });
    BOOST_TEST(devices.chosen(device::Kind::Gpu).name() == "CPU");
    const std::optional<v3d::type::Failure> unopened = devices.unopened();
    const std::string reason = unopened ? unopened->reason : std::string();
    BOOST_TEST(reason.find("it does not load") != std::string::npos, reason);
}

// HIP RT traces on RDNA 4 from HIP 6.4, and an older HIP 6 may not load the code of an RDNA 3 GPU
BOOST_AUTO_TEST_CASE(moya_hip_an_old_runtime_on_a_newer_gpu_asks_for_a_driver_test) {
    std::string reason = refusalOf({ V3D_MOYA_HIP_OLD_RDNA4 });
    BOOST_TEST(reason.find("Stand-in GPU, gfx1201, renders on HIP") != std::string::npos, reason);
    BOOST_TEST(reason.find("6.2.0, so a newer driver is needed") != std::string::npos, reason);
    reason = refusalOf({ V3D_MOYA_HIP_OLD_RDNA3 });
    BOOST_TEST(reason.find("Stand-in GPU, gfx1100, runs none of the HIP device's kernels, and may need a newer driver") != std::string::npos, reason);
}

#ifdef _WIN32
// HIP RT looks under HIP_PATH for a runtime of its own when it is given none. A ROCm there whose
// runtime has the name of the driver's is loaded by neither the HIP library nor HIP RT
BOOST_AUTO_TEST_CASE(moya_hip_a_runtime_under_hip_path_is_not_loaded_test) {
    const boost::filesystem::path rocm = executableDirectory() / boost::filesystem::unique_path("rocm-%%%%%%%%");
    const boost::filesystem::path bin = rocm / "bin";
    boost::filesystem::create_directories(bin);
    const std::vector<std::string> names { "amdhip64_7.dll", "amdhip64_6.dll" };
    for (const std::string & name : names) {
        boost::filesystem::copy_file(V3D_MOYA_HIP_NO_GPU, bin / name);
    }
    {
        const Set path("HIP_PATH", rocm.string());
        const Set other("ROCM_PATH", rocm.string());
        device::CpuDevice host(1);
        const auto device = HipDevice::open(host);
        BOOST_REQUIRE_MESSAGE(device.has_value(), (device ? std::string() : device.error().reason));
        for (const std::string & name : names) {
            BOOST_TEST(GetModuleHandleW((bin / name).make_preferred().wstring().c_str()) == nullptr);
        }
    }
    boost::system::error_code ignored;
    boost::filesystem::remove_all(rocm, ignored);
}
#endif

};  // namespace
};  // namespace v3d::moya::tracing::hip
