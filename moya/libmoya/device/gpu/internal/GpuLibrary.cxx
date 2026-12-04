/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>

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
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/gpu/Module.h>

#include <cstdint>
#include <expected>
#include <string>
#include <system_error>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

std::expected<boost::shared_ptr<GpuLibrary>, v3d::type::Failure> GpuLibrary::open(const boost::filesystem::path & at, const Named & named) {
    const std::string library = named.what + " " + at.string();
#ifdef _WIN32
    void * handle = LoadLibraryW(at.c_str());
    if (handle == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(library + " cannot be loaded: " + std::system_category().message(error));
    }
    FARPROC found = GetProcAddress(static_cast<HMODULE>(handle), named.entry);
    // a function's address converts to another function's type, which the table's entry is
    const auto entry = reinterpret_cast<ModuleEntry>(reinterpret_cast<void (*)()>(found));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    void * handle = dlopen(at.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(library + " cannot be loaded: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
    // POSIX defines the conversion of the object pointer dlsym returns to a function's
    const auto entry = reinterpret_cast<ModuleEntry>(dlsym(handle, named.entry));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    // the object takes the handle here, so each refusal below unloads it
    boost::shared_ptr<GpuLibrary> out(new GpuLibrary(handle, named.index));
    const Module * module = entry == nullptr ? nullptr : entry();
    if (module == nullptr) {
        return v3d::type::fail(library + " exports no table");
    }
    if (module->version != named.version) {
        return v3d::type::fail(library + " has a table of version " + std::to_string(module->version) + ", not the version " +
            std::to_string(named.version) + " this build reads");
    }
    std::expected<Gpu *, v3d::type::Failure> started = module->start(named.index);
    if (!started) {
        return std::unexpected(started.error());
    }
    out->gpu_.reset(*started);
    return out;
}

GpuLibrary::GpuLibrary(void * handle, std::uint32_t index) : handle_(handle), index_(index) {
}

GpuLibrary::~GpuLibrary() {
    // the GPU's code is the library's, so it goes first
    gpu_.reset();
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle_));
#else
    dlclose(handle_);
#endif
}

Gpu & GpuLibrary::gpu() const {
    return *gpu_;
}

std::uint32_t GpuLibrary::index() const {
    return index_;
}

};  // namespace v3d::moya::device::gpu::internal
