/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/hip/internal/RuntimeGpu.h>

#include <hip/hip_runtime_api.h>
#include <hip/hip_version.h>
#include <hiprt/hiprt.h>
#include <hiprt/hiprt_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/internal/Runtime.h>
#include <moya/libmoya/device/hip/internal/RuntimeHierarchies.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <ios>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/path.hpp>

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

namespace v3d::moya::device::hip::internal {

namespace {

/** The numbers of the first GPUs of RDNA 3 and RDNA 4, gfx1100 and gfx1200, read in base 16. **/
constexpr std::uint32_t kRdna3 = 0x1100;
constexpr std::uint32_t kRdna4 = 0x1200;

/**
 * The first HIP on which HIP RT lays its hierarchies out for RDNA 4's hardware. On an older one it
 * lays them out for RDNA 3's, which the kernels compiled for an RDNA 4 GPU do not read.
 **/
#ifdef _WIN32
constexpr int kRdna4Hip = 60400000;
constexpr const char * kRdna4Named = "6.4";
#else
constexpr int kRdna4Hip = 70000000;
constexpr const char * kRdna4Named = "7.0";
#endif

/** The number in a GPU's target, such as 0x1032 for gfx1032, or 0 for a target without one. **/
std::uint32_t numberOf(std::string_view target) {
    constexpr std::string_view kPrefix = "gfx";
    std::uint32_t out = 0;
    if (target.starts_with(kPrefix)) {
        target.remove_prefix(kPrefix.size());
        std::from_chars(target.data(), target.data() + target.size(), out, 16);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }
    return out;
}

};  // namespace

std::expected<gpu::Gpu *, v3d::type::Failure> RuntimeGpu::start(std::uint32_t index) {
    const std::expected<Runtime, v3d::type::Failure> & loaded = chosen();
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const Runtime & runtime = *loaded;
    int count = 0;
    if (const hipError_t result = runtime.deviceCount(&count); result != hipSuccess) {
        return runtime.failed("counting the GPUs", result);
    }
    if (index >= static_cast<std::uint32_t>(count)) {
        return v3d::type::fail("HIP's runtime finds no GPU of index " + std::to_string(index) + ", as its GPUs number " + std::to_string(count));
    }
    hipDevice_t device = 0;
    if (const hipError_t result = runtime.device(&device, static_cast<int>(index)); result != hipSuccess) {
        return runtime.failed("finding GPU " + std::to_string(index), result);
    }
    const std::expected<std::string, v3d::type::Failure> name = named(runtime, device);
    if (!name) {
        return std::unexpected(name.error());
    }
    // the runtime's calls act on the thread's GPU, which each of the GPU's calls makes its own
    if (const hipError_t result = runtime.current(device); result != hipSuccess) {
        return runtime.failed("making GPU " + std::to_string(index) + " the thread's", result);
    }

    // the stages call moya's code through HIP RT's indirect calls, so the compiler cannot bound
    // a thread's stack, and the runtime gives each thread the limit set here
    if (const hipError_t result = runtime.limit(hipLimitStackSize, kStack); result != hipSuccess) {
        return runtime.failed("setting the GPU's stack", result);
    }
    const std::expected<gpu::Code *, v3d::type::Failure> kernels = loadFirst(runtime, codeObjects());
    if (!kernels) {
        return v3d::type::fail(*name + " runs none of the HIP device's kernels: " + kernels.error().reason);
    }
    const std::expected<hiprtContext, v3d::type::Failure> tracing = trace(runtime, device);
    if (!tracing) {
        static_cast<void>(runtime.unload(static_cast<hipModule_t>((*kernels)->module)));
        delete *kernels;  // NOLINT(cppcoreguidelines-owning-memory)
        return v3d::type::fail(*name + " does not trace through HIP RT: " + tracing.error().reason);
    }
    return new RuntimeGpu(runtime, *name, device, *tracing, *kernels);  // NOLINT(cppcoreguidelines-owning-memory)
}

const std::expected<Runtime, v3d::type::Failure> & RuntimeGpu::chosen() {
    static const std::expected<Runtime, v3d::type::Failure> kRuntime = Runtime::first(Runtime::wanted(self().parent_path()), &RuntimeGpu::runs);
    return kRuntime;
}

std::expected<void, v3d::type::Failure> RuntimeGpu::runs(const Runtime & runtime, hipDevice_t device) {
    const std::expected<std::string, v3d::type::Failure> name = named(runtime, device);
    if (!name) {
        return std::unexpected(name.error());
    }
    hipDeviceProp_t properties {};
    if (const hipError_t result = runtime.properties(&properties, device); result != hipSuccess) {
        return runtime.failed("asking which GPU " + *name + " is", result);
    }
    int driver = 0;
    if (const hipError_t result = runtime.driverVersion(&driver); result != hipSuccess) {
        return runtime.failed("asking the driver's version", result);
    }
    const std::string target = static_cast<const char *>(properties.gcnArchName);
    if (numberOf(target) >= kRdna4 && driver < kRdna4Hip) {
        return v3d::type::fail(*name + ", " + target + ", renders on HIP " + kRdna4Named + " or later, and this is " + runtime.name() + ", so a newer driver is needed");
    }
    if (const hipError_t result = runtime.current(device); result != hipSuccess) {
        return runtime.failed("making " + *name + " the thread's", result);
    }
    const std::expected<gpu::Code *, v3d::type::Failure> kernels = loadFirst(runtime, codeObjects());
    if (!kernels) {
        // kernels are compiled for the GPUs of RDNA 2 and later, which an old HIP 6 may not know
        const bool old = runtime.major() < HIP_VERSION_MAJOR && numberOf(target) >= kRdna3;
        return v3d::type::fail(*name + ", " + target + ", runs none of the HIP device's kernels" +
            (old ? ", and may need a newer driver than one with " + runtime.name() : "") + ": " + kernels.error().reason);
    }
    static_cast<void>(runtime.unload(static_cast<hipModule_t>((*kernels)->module)));
    delete *kernels;  // NOLINT(cppcoreguidelines-owning-memory)
    return {};
}

std::vector<std::string> RuntimeGpu::codeObjects() {
    const boost::filesystem::path directory = self().parent_path();
    std::vector<std::string> out;
    for (const std::string & file : split(V3D_MOYA_HIP_CODE_OBJECTS)) {
        out.push_back((directory / file).string());
    }
    return out;
}

std::expected<std::string, v3d::type::Failure> RuntimeGpu::named(const Runtime & runtime, hipDevice_t device) {
    std::string name(kName, '\0');
    if (const hipError_t result = runtime.deviceName(name.data(), kName, device); result != hipSuccess) {
        return runtime.failed("naming the GPU", result);
    }
    name.resize(name.find('\0') == std::string::npos ? name.size() : name.find('\0'));
    return name;
}

std::expected<hiprtContext, v3d::type::Failure> RuntimeGpu::trace(const Runtime & runtime, hipDevice_t device) {
    hipCtx_t context = nullptr;
    if (const hipError_t result = runtime.retain(&context, device); result != hipSuccess) {
        return runtime.failed("taking the GPU's primary context", result);
    }
    const hiprtContextCreationInput input { .ctxt = context, .device = device, .deviceType = hiprtDeviceAMD };
    hiprtContext out = nullptr;
    hiprtSetHipRuntime(runtime.file.string().c_str());
    if (const hiprtError result = hiprtCreateContext(HIPRT_API_VERSION, input, out); result != hiprtSuccess) {
        static_cast<void>(runtime.unretain(device));
        return v3d::type::fail("HIP RT's context was not made, with HIP RT's error " + std::to_string(static_cast<int>(result)));
    }
    return out;
}

RuntimeGpu::RuntimeGpu(const Runtime & runtime, std::string name, hipDevice_t device, hiprtContext tracing, gpu::Code * kernels) :
    runtime_(runtime), name_(std::move(name)), device_(device), tracing_(tracing), kernels_(kernels) {
}

RuntimeGpu::~RuntimeGpu() {
    unload(kernels_);
    // nothing can be done about a context HIP RT or the runtime will not give back
    static_cast<void>(hiprtDestroyContext(tracing_));
    static_cast<void>(runtime_.unretain(device_));
}

std::string RuntimeGpu::name() const {
    // a code object is named after its source, then its target
    const std::string stem = kernels_->path.stem().string();
    const std::size_t bar = stem.rfind('_');
    return name_ + ", " + (bar == std::string::npos ? stem : stem.substr(bar + 1)) + ", " + runtime_.name();
}

std::string RuntimeGpu::undenoised() const {
    // OIDN's HIP device looks for the runtime of the major version it was built for, by name
    if (runtime_.major() == HIP_VERSION_MAJOR) {
        return {};
    }
    return "OIDN needs HIP " + std::to_string(HIP_VERSION_MAJOR) + ", and the GPU renders on " + runtime_.name();
}

std::expected<void *, v3d::type::Failure> RuntimeGpu::allocate(std::size_t bytes) {
    void * address = nullptr;
    if (bytes == 0) {
        return address;
    }
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    if (const hipError_t result = runtime_.allocate(&address, bytes); result != hipSuccess) {
        return runtime_.failed("allocating " + std::to_string(bytes) + " bytes on the GPU", result);
    }
    return address;
}

std::expected<std::size_t, v3d::type::Failure> RuntimeGpu::available() {
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    std::size_t free = 0;
    std::size_t total = 0;
    if (const hipError_t result = runtime_.memory(&free, &total); result != hipSuccess) {
        return runtime_.failed("asking how much of the GPU's memory is free", result);
    }
    return free;
}

void RuntimeGpu::release(void * address) noexcept {
    if (address != nullptr) {
        // nothing can be done about memory the runtime will not take back
        std::ignore = current();
        static_cast<void>(runtime_.free(address));
    }
}

std::expected<void, v3d::type::Failure> RuntimeGpu::upload(void * to, const void * from, std::size_t bytes) {
    if (bytes == 0) {
        return {};
    }
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    // the runtime's copy takes its source as writable, though it only reads it
    if (const hipError_t result = runtime_.toDevice(to, const_cast<void *>(from), bytes); result != hipSuccess) {  // NOLINT(cppcoreguidelines-pro-type-const-cast)
        return runtime_.failed("copying " + std::to_string(bytes) + " bytes to the GPU", result);
    }
    return {};
}

std::expected<void, v3d::type::Failure> RuntimeGpu::download(void * to, const void * from, std::size_t bytes) {
    if (bytes == 0) {
        return {};
    }
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    // the runtime takes a device address as writable, though this copy only reads it
    if (const hipError_t result = runtime_.toHost(to, const_cast<void *>(from), bytes); result != hipSuccess) {  // NOLINT(cppcoreguidelines-pro-type-const-cast)
        return runtime_.failed("copying " + std::to_string(bytes) + " bytes from the GPU", result);
    }
    return {};
}

std::expected<gpu::Code *, v3d::type::Failure> RuntimeGpu::load(const std::vector<std::string> & paths) {
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    return loadFirst(runtime_, paths);
}

void RuntimeGpu::unload(gpu::Code * code) noexcept {
    if (code != nullptr) {
        // nothing can be done about a code object the runtime will not unload
        std::ignore = current();
        static_cast<void>(runtime_.unload(static_cast<hipModule_t>(code->module)));
        delete code;  // NOLINT(cppcoreguidelines-owning-memory)
    }
}

std::expected<void, v3d::type::Failure> RuntimeGpu::current() const {
    if (const hipError_t result = runtime_.current(device_); result != hipSuccess) {
        return runtime_.failed("making GPU " + std::to_string(device_) + " the thread's", result);
    }
    return {};
}

const gpu::Code & RuntimeGpu::kernels() const {
    return *kernels_;
}

std::expected<void, v3d::type::Failure> RuntimeGpu::launch(const gpu::Code & code, const char * kernel, const void * params, gpu::Region region) {
    if (region.width == 0 || region.height == 0) {
        return {};
    }
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    hipFunction_t function = nullptr;
    if (const hipError_t result = runtime_.function(&function, static_cast<hipModule_t>(code.module), kernel); result != hipSuccess) {
        return runtime_.failed(std::string("finding the kernel ") + kernel + " in " + code.path.filename().string(), result);
    }
    const unsigned int across = (region.width + kSide - 1) / kSide;
    const unsigned int down = (region.height + kSide - 1) / kSide;
    void * arguments[] = { static_cast<void *>(&params), static_cast<void *>(&region) };
    if (const hipError_t result = runtime_.launch(function, across, down, 1, kSide, kSide, 1, 0, nullptr, arguments, nullptr); result != hipSuccess) {
        return runtime_.failed(std::string("launching ") + kernel, result);
    }
    if (const hipError_t result = runtime_.synchronize(); result != hipSuccess) {
        return runtime_.failed(std::string("running ") + kernel, result);
    }
    return {};
}

std::expected<Hierarchies *, v3d::type::Failure> RuntimeGpu::build(const HierarchiesInput & input, const Hierarchies * earlier) {
    if (const std::expected<void, v3d::type::Failure> made = current(); !made) {
        return std::unexpected(made.error());
    }
    return RuntimeHierarchies::build(runtime_, tracing_, input, dynamic_cast<const RuntimeHierarchies *>(earlier));
}

std::expected<gpu::Code *, v3d::type::Failure> RuntimeGpu::loadFirst(const Runtime & runtime, const std::vector<std::string> & paths) {
    std::string reasons;
    for (const std::string & candidate : paths) {
        boost::filesystem::ifstream file(boost::filesystem::path(candidate), std::ios::binary);
        const std::vector<char> image { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
        if (image.empty()) {
            reasons += "; " + candidate + " is not read";
            continue;
        }
        hipModule_t module = nullptr;
        const hipError_t result = runtime.loadData(&module, image.data());
        if (result == hipSuccess) {
            return new gpu::Code { .module = module, .path = candidate };  // NOLINT(cppcoreguidelines-owning-memory)
        }
        reasons += "; " + candidate + ": " + runtime.errorString(result);
    }
    return v3d::type::fail("the GPU runs none of the code objects" + reasons);
}

boost::filesystem::path RuntimeGpu::self() {
#ifdef _WIN32
    HMODULE module = nullptr;
    // the address of a function of this library names the library
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&RuntimeGpu::self),  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        &module);
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size()) {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);
    }
#else
    Dl_info info {};
    dladdr(reinterpret_cast<void *>(&RuntimeGpu::self), &info);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    return info.dli_fname == nullptr ? boost::filesystem::path() : boost::filesystem::path(info.dli_fname);
#endif
}

std::vector<std::string> RuntimeGpu::split(const std::string & joined) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= joined.size()) {
        const std::size_t bar = joined.find('|', start);
        const std::size_t end = bar == std::string::npos ? joined.size() : bar;
        if (end > start) {
            out.push_back(joined.substr(start, end - start));
        }
        start = end + 1;
    }
    return out;
}

};  // namespace v3d::moya::device::hip::internal
