/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/DriverGpu.h>

#include <cuda.h>
// defines OptiX's table of calls, which the stubs call through once optixInit() fills it
#include <optix_function_table_definition.h>  // IWYU pragma: keep
#include <optix_stubs.h>
#include <optix_types.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/Launch.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/cuda/internal/Callables.h>
#include <moya/libmoya/device/cuda/internal/Current.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>
#include <moya/libmoya/device/cuda/internal/DriverStructures.h>
#include <moya/libmoya/device/cuda/internal/Programs.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/gpu/Region.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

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

namespace v3d::moya::device::cuda::internal {

namespace {

/**
 * OptiX, loaded from NVIDIA's driver once, at the first call, for the life of the process.
 *
 * @return success, or why OptiX does not load: the driver holds no OptiX, or one older than the
 *         headers the library was built with
 **/
const std::expected<void, v3d::type::Failure> & optixLoaded() {
    // process-wide: OptiX's table of calls is one for the process
    static const std::expected<void, v3d::type::Failure> kLoaded = []() -> std::expected<void, v3d::type::Failure> {
        if (const OptixResult result = optixInit(); result != OPTIX_SUCCESS) {
            return optixFailed("OptiX does not load from NVIDIA's driver", result);
        }
        return {};
    }();
    return kLoaded;
}

/** A device address as the driver takes it. **/
CUdeviceptr addressOf(const void * address) {
    return std::bit_cast<CUdeviceptr>(address);
}

};  // namespace

std::expected<gpu::Gpu *, v3d::type::Failure> DriverGpu::start(std::uint32_t index) {
    const std::expected<Driver, v3d::type::Failure> & loaded = Driver::loaded();
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    const Driver & driver = *loaded;
    int count = 0;
    if (const CUresult result = driver.deviceCount(&count); result != CUDA_SUCCESS) {
        return driver.failed("counting the GPUs", result);
    }
    if (index >= static_cast<std::uint32_t>(count)) {
        return v3d::type::fail("CUDA's driver finds no GPU of index " + std::to_string(index) + ", as its GPUs number " + std::to_string(count));
    }
    CUdevice device = 0;
    if (const CUresult result = driver.device(&device, static_cast<int>(index)); result != CUDA_SUCCESS) {
        return driver.failed("finding GPU " + std::to_string(index), result);
    }
    CUcontext context = nullptr;
    if (const CUresult result = driver.retain(&context, device); result != CUDA_SUCCESS) {
        return driver.failed("taking the GPU's primary context", result);
    }
    // from here the GPU gives back the context, and whatever else open() made, when it is deleted
    std::unique_ptr<DriverGpu> out(new DriverGpu(driver, device, context));
    if (const std::expected<void, v3d::type::Failure> opened = out->open(); !opened) {
        return std::unexpected(opened.error());
    }
    return out.release();
}

DriverGpu::DriverGpu(const Driver & driver, CUdevice device, CUcontext context) : driver_(driver), device_(device), context_(context) {
}

std::expected<void, v3d::type::Failure> DriverGpu::open() {
    std::string name(kName, '\0');
    if (const CUresult result = driver_.deviceName(name.data(), kName, device_); result != CUDA_SUCCESS) {
        return driver_.failed("naming the GPU", result);
    }
    name.resize(name.find('\0') == std::string::npos ? name.size() : name.find('\0'));
    int major = 0;
    int minor = 0;
    if (const CUresult result = driver_.attribute(&major, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR, device_); result != CUDA_SUCCESS) {
        return driver_.failed("asking the GPU's architecture", result);
    }
    if (const CUresult result = driver_.attribute(&minor, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR, device_); result != CUDA_SUCCESS) {
        return driver_.failed("asking the GPU's architecture", result);
    }
    name_ = name + ", sm_" + std::to_string(major) + std::to_string(minor);

    const std::expected<void, v3d::type::Failure> & optix = optixLoaded();
    if (!optix) {
        return v3d::type::fail(name + " does not trace through OptiX: " + optix.error().reason);
    }
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return made;
    }
    const OptixDeviceContextOptions options {};
    if (const OptixResult result = optixDeviceContextCreate(context_, &options, &optix_); result != OPTIX_SUCCESS) {
        return optixFailed(name + " does not trace through OptiX: OptiX's context was not made", result);
    }
    callables_ = std::make_unique<Callables>(optix_);
    if (const CUresult result = driver_.allocate(&launched_, sizeof(Launch)); result != CUDA_SUCCESS) {
        return driver_.failed("allocating the launch on the GPU", result);
    }
    std::vector<std::string> paths;
    paths.push_back((self().parent_path() / V3D_MOYA_CUDA_MODULE).string());
    const std::lock_guard lock(launching_);
    const std::expected<gpu::Code *, v3d::type::Failure> kernels = loadFirst(paths);
    if (!kernels) {
        return v3d::type::fail(name + " runs none of the CUDA device's programs: " + kernels.error().reason);
    }
    kernels_ = *kernels;
    return {};
}

DriverGpu::~DriverGpu() {
    {
        const Current current(driver_, context_);
        unload(kernels_);
        callables_.reset();
        // nothing can be done about memory or a context the driver or OptiX will not give back
        if (launched_ != 0) {
            static_cast<void>(driver_.free(launched_));
        }
        if (optix_ != nullptr) {
            static_cast<void>(optixDeviceContextDestroy(optix_));
        }
    }
    static_cast<void>(driver_.unretain(device_));
}

std::string DriverGpu::name() const {
    return name_;
}

std::expected<void *, v3d::type::Failure> DriverGpu::allocate(std::size_t bytes) {
    if (bytes == 0) {
        return nullptr;
    }
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return std::unexpected(made.error());
    }
    CUdeviceptr address = 0;
    if (const CUresult result = driver_.allocate(&address, bytes); result != CUDA_SUCCESS) {
        return driver_.failed("allocating " + std::to_string(bytes) + " bytes on the GPU", result);
    }
    return std::bit_cast<void *>(address);
}

std::expected<std::size_t, v3d::type::Failure> DriverGpu::available() {
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return std::unexpected(made.error());
    }
    std::size_t free = 0;
    std::size_t total = 0;
    if (const CUresult result = driver_.memory(&free, &total); result != CUDA_SUCCESS) {
        return driver_.failed("asking how much of the GPU's memory is free", result);
    }
    return free;
}

void DriverGpu::release(void * address) noexcept {
    if (address != nullptr) {
        const Current current(driver_, context_);
        // nothing can be done about memory the driver will not take back
        static_cast<void>(driver_.free(addressOf(address)));
    }
}

std::expected<void, v3d::type::Failure> DriverGpu::upload(void * to, const void * from, std::size_t bytes) {
    if (bytes == 0) {
        return {};
    }
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return made;
    }
    if (const CUresult result = driver_.toDevice(addressOf(to), from, bytes); result != CUDA_SUCCESS) {
        return driver_.failed("copying " + std::to_string(bytes) + " bytes to the GPU", result);
    }
    return {};
}

std::expected<void, v3d::type::Failure> DriverGpu::download(void * to, const void * from, std::size_t bytes) {
    if (bytes == 0) {
        return {};
    }
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return made;
    }
    if (const CUresult result = driver_.toHost(to, addressOf(from), bytes); result != CUDA_SUCCESS) {
        return driver_.failed("copying " + std::to_string(bytes) + " bytes from the GPU", result);
    }
    return {};
}

std::expected<gpu::Code *, v3d::type::Failure> DriverGpu::load(const std::vector<std::string> & paths) {
    const std::lock_guard lock(launching_);
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return std::unexpected(made.error());
    }
    return loadFirst(paths);
}

std::expected<gpu::Code *, v3d::type::Failure> DriverGpu::loadFirst(const std::vector<std::string> & paths) {
    std::string reasons;
    for (const std::string & candidate : paths) {
        std::expected<std::unique_ptr<Programs>, v3d::type::Failure> programs = Programs::load(driver_, optix_, *callables_, candidate);
        if (programs) {
            programs_.insert(programs->get());
            return new gpu::Code { .module = programs->release(), .path = candidate };  // NOLINT(cppcoreguidelines-owning-memory)
        }
        reasons += "; " + programs.error().reason;
    }
    return v3d::type::fail("the GPU runs none of the modules" + reasons);
}

void DriverGpu::unload(gpu::Code * code) noexcept {
    if (code != nullptr) {
        const std::lock_guard lock(launching_);
        const Current current(driver_, context_);
        programs_.erase(static_cast<Programs *>(code->module));
        delete static_cast<Programs *>(code->module);  // NOLINT(cppcoreguidelines-owning-memory)
        delete code;  // NOLINT(cppcoreguidelines-owning-memory)
    }
}

const gpu::Code & DriverGpu::kernels() const {
    return *kernels_;
}

std::expected<void, v3d::type::Failure> DriverGpu::launch(const gpu::Code & code, const char * kernel, const void * params, gpu::Region region) {
    if (region.width == 0 || region.height == 0) {
        return {};
    }
    const std::lock_guard lock(launching_);
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return made;
    }
    const std::expected<const Programs::Entry *, v3d::type::Failure> entry = static_cast<Programs *>(code.module)->entry(kernel);
    if (!entry) {
        return std::unexpected(entry.error());
    }
    const Launch launch { .params = params, .left = region.left, .top = region.top, .width = region.width, .height = region.height };
    if (const CUresult result = driver_.toDevice(launched_, &launch, sizeof(launch)); result != CUDA_SUCCESS) {
        return driver_.failed(std::string("copying the launch of ") + kernel + " to the GPU", result);
    }
    if (const OptixResult result = optixLaunch((*entry)->pipeline, nullptr, launched_, sizeof(launch), &(*entry)->table, region.width, region.height, 1);
        result != OPTIX_SUCCESS) {
        return optixFailed(std::string("launching ") + kernel, result);
    }
    if (const CUresult result = driver_.synchronize(); result != CUDA_SUCCESS) {
        return driver_.failed(std::string("running ") + kernel, result);
    }
    return {};
}

std::expected<Structures *, v3d::type::Failure> DriverGpu::build(const StructuresInput & input, Structures * earlier) {
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return std::unexpected(made.error());
    }
    // the GPU's launch lock keeps a build from refitting a mesh a launch is tracing
    const std::lock_guard lock(launching_);
    return DriverStructures::build(driver_, context_, optix_, input, dynamic_cast<DriverStructures *>(earlier));
}

std::expected<void, v3d::type::Failure> DriverGpu::callables(const CallablesInput & input) {
    const std::lock_guard lock(launching_);
    const Current current(driver_, context_);
    if (const std::expected<void, v3d::type::Failure> made = current.made(); !made) {
        return made;
    }
    // no pipeline may link the callables while they change, and each is made again as it launches
    for (Programs * programs : programs_) {
        programs->forget();
    }
    return callables_->make(input);
}

boost::filesystem::path DriverGpu::self() {
#ifdef _WIN32
    HMODULE module = nullptr;
    // the address of a function of this library names the library
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&DriverGpu::self),  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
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
    dladdr(reinterpret_cast<void *>(&DriverGpu::self), &info);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    return info.dli_fname == nullptr ? boost::filesystem::path() : boost::filesystem::path(info.dli_fname);
#endif
}

};  // namespace v3d::moya::device::cuda::internal
