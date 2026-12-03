/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/internal/HipLibrary.h>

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

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Module.h>

#include <expected>
#include <string>
#include <system_error>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

namespace {

boost::filesystem::path file() {
#ifdef _WIN32
    return executableDirectory() / "moya_hip.dll";
#else
    return executableDirectory() / "moya_hip.so";
#endif
}

};  // namespace

std::expected<boost::shared_ptr<HipLibrary>, v3d::type::Failure> HipLibrary::open() {
    return open(file());
}

std::expected<boost::shared_ptr<HipLibrary>, v3d::type::Failure> HipLibrary::open(const boost::filesystem::path & at) {
    const std::string named = "the HIP library " + at.string();
#ifdef _WIN32
    void * handle = LoadLibraryW(at.c_str());
    if (handle == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(named + " cannot be loaded: " + std::system_category().message(error));
    }
    FARPROC found = GetProcAddress(static_cast<HMODULE>(handle), hip::kModuleEntry);
    // a function's address converts to another function's type, which the table's entry is
    const auto entry = reinterpret_cast<hip::ModuleEntry>(reinterpret_cast<void (*)()>(found));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    void * handle = dlopen(at.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(named + " cannot be loaded: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
    // POSIX defines the conversion of the object pointer dlsym returns to a function's
    const auto entry = reinterpret_cast<hip::ModuleEntry>(dlsym(handle, hip::kModuleEntry));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    // the object takes the handle here, so each refusal below unloads it
    boost::shared_ptr<HipLibrary> library(new HipLibrary(handle));
    const hip::Module * module = entry == nullptr ? nullptr : entry();
    if (module == nullptr) {
        return v3d::type::fail(named + " exports no table");
    }
    if (module->version != hip::kModuleVersion) {
        return v3d::type::fail(named + " has a table of version " + std::to_string(module->version) + ", not the version " +
            std::to_string(hip::kModuleVersion) + " this build reads");
    }
    std::expected<hip::Gpu *, v3d::type::Failure> started = module->start();
    if (!started) {
        return std::unexpected(started.error());
    }
    library->gpu_.reset(*started);
    return library;
}

HipLibrary::HipLibrary(void * handle) : handle_(handle) {
}

HipLibrary::~HipLibrary() {
    // the GPU's code is the library's, so it goes first
    gpu_.reset();
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle_));
#else
    dlclose(handle_);
#endif
}

hip::Gpu & HipLibrary::gpu() const {
    return *gpu_;
}

std::string HipLibrary::path() {
    return file().string();
}

};  // namespace v3d::moya::device::gpu::internal
