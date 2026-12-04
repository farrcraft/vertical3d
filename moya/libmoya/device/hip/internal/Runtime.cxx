/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/hip/internal/Runtime.h>

#include <hip/hip_runtime_api.h>

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <system_error>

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

const std::expected<Runtime, v3d::type::Failure> & Runtime::loaded() {
    // process-wide: HIP's runtime is loaded and started once in a process
    static const std::expected<Runtime, v3d::type::Failure> kRuntime = load();
    return kRuntime;
}

std::unexpected<v3d::type::Failure> Runtime::failed(const std::string & doing, hipError_t result) const {
    return std::unexpected(v3d::type::Failure { .reason = doing + ": " + errorString(result) });
}

std::expected<void *, v3d::type::Failure> Runtime::open(const std::string & named) {
#ifdef _WIN32
    // A path is searched from its own directory, so that the runtime finds the libraries it loads
    // beside it. Windows searches there only for a path written with backslashes.
    const std::wstring path = boost::filesystem::path(named).make_preferred().wstring();
    void * library = LoadLibraryExW(path.c_str(), nullptr, path.find(L'\\') == std::wstring::npos ? 0 : LOAD_WITH_ALTERED_SEARCH_PATH);
    if (library == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(named + " does not load: " + std::system_category().message(error));
    }
#else
    void * library = dlopen(named.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(named + " does not load: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
#endif
    return library;
}

template <typename F>
std::expected<void, v3d::type::Failure> Runtime::resolve(void * library, const char * name, F & call) {
#ifdef _WIN32
    // a function's address converts to another function's type, which the call's is
    call = reinterpret_cast<F>(reinterpret_cast<void (*)()>(GetProcAddress(static_cast<HMODULE>(library), name)));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    call = reinterpret_cast<F>(dlsym(library, name));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    if (call == nullptr) {
        return v3d::type::fail(std::string("the HIP runtime has no ") + name);
    }
    return {};
}

std::expected<Runtime, v3d::type::Failure> Runtime::load() {
    const boost::filesystem::path built = V3D_MOYA_HIP_RUNTIME;
    std::expected<void *, v3d::type::Failure> library = open(built.string());
    if (!library) {
        const std::expected<void *, v3d::type::Failure> named = open(built.filename().string());
        if (!named) {
            return v3d::type::fail("the HIP runtime does not load: " + library.error().reason + "; " + named.error().reason);
        }
        library = named;
    }
    // the runtime stays loaded for the life of the process
    Runtime out;
    void * const from = *library;
    const std::expected<void, v3d::type::Failure> found = resolve(from, "hipInit", out.init)
        .and_then([&] { return resolve(from, "hipGetDeviceCount", out.deviceCount); })
        .and_then([&] { return resolve(from, "hipDeviceGet", out.device); })
        .and_then([&] { return resolve(from, "hipSetDevice", out.current); })
        .and_then([&] { return resolve(from, "hipDeviceGetName", out.deviceName); })
        .and_then([&] { return resolve(from, "hipGetErrorString", out.errorString); })
        .and_then([&] { return resolve(from, "hipModuleLoadData", out.loadData); })
        .and_then([&] { return resolve(from, "hipModuleUnload", out.unload); })
        .and_then([&] { return resolve(from, "hipModuleGetFunction", out.function); })
        .and_then([&] { return resolve(from, "hipModuleLaunchKernel", out.launch); })
        .and_then([&] { return resolve(from, "hipDeviceSynchronize", out.synchronize); })
        .and_then([&] { return resolve(from, "hipDeviceSetLimit", out.limit); })
        .and_then([&] { return resolve(from, "hipMalloc", out.allocate); })
        .and_then([&] { return resolve(from, "hipFree", out.free); })
        .and_then([&] { return resolve(from, "hipMemcpyHtoD", out.toDevice); })
        .and_then([&] { return resolve(from, "hipMemcpyDtoH", out.toHost); })
        .and_then([&] { return resolve(from, "hipMemGetInfo", out.memory); })
        .and_then([&] { return resolve(from, "hipDevicePrimaryCtxRetain", out.retain); })
        .and_then([&] { return resolve(from, "hipDevicePrimaryCtxRelease", out.unretain); });
    if (!found) {
        return std::unexpected(found.error());
    }
#ifdef _WIN32
    std::wstring file(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(static_cast<HMODULE>(from), file.data(), static_cast<DWORD>(file.size()));
        if (length < file.size()) {
            file.resize(length);
            break;
        }
        file.resize(file.size() * 2);
    }
    out.file = file;
#else
    Dl_info info {};
    if (dladdr(reinterpret_cast<void *>(out.init), &info) != 0 && info.dli_fname != nullptr) {  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        out.file = info.dli_fname;
    }
#endif
    if (const hipError_t started = out.init(0); started != hipSuccess) {
        return out.failed("the HIP runtime does not start", started);
    }
    int devices = 0;
    if (out.deviceCount(&devices) != hipSuccess || devices == 0) {
        return v3d::type::fail("the HIP runtime finds no GPU");
    }
    return out;
}

};  // namespace v3d::moya::device::hip::internal
