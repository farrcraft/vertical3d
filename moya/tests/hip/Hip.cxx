/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Hip.h"

#include <hip/hip_runtime_api.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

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

namespace v3d::moya::tracing::hip {
namespace {

/** The threads of a block a launch runs. **/
constexpr unsigned kBlock = 64;

/**
 * ROCm's HIP runtime and the calls the suite makes through it, looked up by name, so that the
 * suite links nothing from HIP and starts on a machine without it.
 **/
struct Runtime {
    decltype(&::hipInit) init { nullptr };
    decltype(&::hipGetDeviceCount) deviceCount { nullptr };
    decltype(&::hipGetErrorString) errorString { nullptr };
    decltype(&::hipModuleLoadData) loadData { nullptr };
    decltype(&::hipModuleUnload) unload { nullptr };
    decltype(&::hipModuleGetFunction) function { nullptr };
    decltype(&::hipModuleLaunchKernel) launch { nullptr };
    decltype(&::hipDeviceSynchronize) synchronize { nullptr };
    // hipMalloc is overloaded for typed pointers, so its plain form is named
    using Allocate = hipError_t (*)(void **, std::size_t);
    Allocate allocate { nullptr };
    decltype(&::hipFree) free { nullptr };
    decltype(&::hipMemcpyHtoD) toDevice { nullptr };
    decltype(&::hipMemcpyDtoH) toHost { nullptr };

    /** Why the runtime cannot be used, or nothing when it can. **/
    std::string failure;
};

/** Looks up a call by name, and notes its absence. **/
template <typename F>
void resolve(void * library, const char * name, F & call, std::string & failure) {
#ifdef _WIN32
    // a function's address converts to another function's type, which the call's is
    call = reinterpret_cast<F>(reinterpret_cast<void (*)()>(GetProcAddress(static_cast<HMODULE>(library), name)));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    call = reinterpret_cast<F>(dlsym(library, name));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    if (call == nullptr && failure.empty()) {
        failure = std::string("the HIP runtime has no ") + name;
    }
}

/** Loads the runtime and finds a device, once. **/
Runtime loaded() {
    Runtime out;
#ifdef _WIN32
    // Searched from the runtime's own directory, so that it finds the libraries it loads beside it.
    // Windows searches there only for a path written with backslashes.
    std::string path = V3D_MOYA_HIP_RUNTIME;
    std::replace(path.begin(), path.end(), '/', '\\');
    void * library = LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    // taken before anything else can set the thread's last error
    const std::string why = library == nullptr ? std::system_category().message(static_cast<int>(GetLastError())) : std::string();
#else
    void * library = dlopen(V3D_MOYA_HIP_RUNTIME, RTLD_NOW | RTLD_LOCAL);
    const std::string why = library == nullptr ? std::string(dlerror()) : std::string();
#endif
    if (library == nullptr) {
        out.failure = std::string("the HIP runtime does not load from ") + V3D_MOYA_HIP_RUNTIME + ": " + why;
        return out;
    }
    resolve(library, "hipInit", out.init, out.failure);
    resolve(library, "hipGetDeviceCount", out.deviceCount, out.failure);
    resolve(library, "hipGetErrorString", out.errorString, out.failure);
    resolve(library, "hipModuleLoadData", out.loadData, out.failure);
    resolve(library, "hipModuleUnload", out.unload, out.failure);
    resolve(library, "hipModuleGetFunction", out.function, out.failure);
    resolve(library, "hipModuleLaunchKernel", out.launch, out.failure);
    resolve(library, "hipDeviceSynchronize", out.synchronize, out.failure);
    resolve(library, "hipMalloc", out.allocate, out.failure);
    resolve(library, "hipFree", out.free, out.failure);
    resolve(library, "hipMemcpyHtoD", out.toDevice, out.failure);
    resolve(library, "hipMemcpyDtoH", out.toHost, out.failure);
    if (!out.failure.empty()) {
        return out;
    }
    if (const hipError_t started = out.init(0); started != hipSuccess) {
        out.failure = std::string("the HIP runtime does not start: ") + out.errorString(started);
        return out;
    }
    int devices = 0;
    if (out.deviceCount(&devices) != hipSuccess || devices == 0) {
        out.failure = "the HIP runtime finds no device";
    }
    return out;
}

const Runtime & runtime() {
    static const Runtime kRuntime = loaded();
    return kRuntime;
}

/** A call the runtime gives. Throws when the runtime did not load, and the call is missing. **/
template <typename F>
F needed(F call) {
    if (call == nullptr) {
        throw std::runtime_error("the HIP runtime is not loaded: " + runtime().failure);
    }
    return call;
}

/** Throws with what a call was doing and the runtime's reason, unless it succeeded. **/
void check(hipError_t result, const std::string & doing) {
    if (result != hipSuccess) {
        throw std::runtime_error(doing + ": " + needed(runtime().errorString)(result));
    }
}

};  // namespace

std::string unavailable() {
    return runtime().failure;
}

std::vector<std::string> codeObjects(const std::string & joined) {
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

Module::Module(const std::vector<std::string> & paths) {
    std::string reasons;
    for (const std::string & candidate : paths) {
        std::ifstream file(candidate, std::ios::binary);
        const std::vector<char> image { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
        if (image.empty()) {
            reasons += "\n" + candidate + ": not read";
            continue;
        }
        hipModule_t module = nullptr;
        const hipError_t result = needed(runtime().loadData)(&module, image.data());
        if (result == hipSuccess) {
            module_ = module;
            path_ = candidate;
            return;
        }
        reasons += "\n" + candidate + ": " + needed(runtime().errorString)(result);
    }
    throw std::runtime_error("the device runs none of the code objects:" + reasons);
}

Module::~Module() {
    // a destructor has nowhere to report a failure
    if (const auto unload = runtime().unload; unload != nullptr) {
        static_cast<void>(unload(static_cast<hipModule_t>(module_)));
    }
}

const std::string & Module::path() const {
    return path_;
}

void Module::launch(const char * name, std::uint32_t count, void ** arguments) const {
    hipFunction_t kernel = nullptr;
    check(needed(runtime().function)(&kernel, static_cast<hipModule_t>(module_), name), std::string("finding ") + name);
    const unsigned blocks = (count + kBlock - 1) / kBlock;
    check(needed(runtime().launch)(kernel, blocks, 1, 1, kBlock, 1, 1, 0, nullptr, arguments, nullptr), std::string("launching ") + name);
    check(needed(runtime().synchronize)(), std::string("running ") + name);
}

Buffer::Buffer(std::size_t size) : size_(size) {
    check(needed(runtime().allocate)(&address_, size), "allocating " + std::to_string(size) + " bytes");
}

Buffer::~Buffer() {
    // a destructor has nowhere to report a failure
    if (const auto free = runtime().free; free != nullptr) {
        static_cast<void>(free(address_));
    }
}

void * Buffer::address() const {
    return address_;
}

void Buffer::upload(const void * from) const {
    check(needed(runtime().toDevice)(address_, from, size_), "copying to the device");
}

void Buffer::download(void * to) const {
    check(needed(runtime().toHost)(to, address_, size_), "copying from the device");
}

};  // namespace v3d::moya::tracing::hip
