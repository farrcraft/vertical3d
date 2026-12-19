/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuLibrary.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifndef _M_ARM64
#include <intrin.h>
#include <immintrin.h>
#endif
#else
#include <dlfcn.h>
#endif

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/cpu/Module.h>

#include <cstdint>
#include <expected>
#include <string>
#include <system_error>
#include <utility>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device {

namespace {

#if defined(_WIN32) && !defined(_M_ARM64)

/** The leaves of cpuid that report the processor's features and its extended features. **/
constexpr int kFeatures = 1;
constexpr int kExtended = 7;

/** The feature bits: of ECX from the first leaf, and of EBX from the extended one. **/
constexpr int kFma = 12;
constexpr int kOsxsave = 27;
constexpr int kAvx = 28;
constexpr int kBmi1 = 3;
constexpr int kAvx2 = 5;
constexpr int kBmi2 = 8;
constexpr int kAvx512F = 16;
constexpr int kAvx512Dq = 17;
constexpr int kAvx512Bw = 30;
constexpr int kAvx512Vl = 31;

/** The state XCR0 says the operating system saves: SSE and AVX, then the AVX-512 registers too. **/
constexpr std::uint64_t kYmmState = 0x6U;
constexpr std::uint64_t kZmmState = 0xe6U;

/** A bit of a register cpuid gives. **/
bool has(int value, int bit) {
    return (static_cast<unsigned int>(value) & (1U << static_cast<unsigned int>(bit))) != 0;
}

#endif

boost::filesystem::path file(cpu::Isa isa) {
#ifdef _WIN32
    const char * extension = ".dll";
#elifdef __APPLE__
    const char * extension = ".dylib";
#else
    const char * extension = ".so";
#endif
    return runtimeDirectory() / ("moya_cpu_" + isaName(isa) + extension);
}

};  // namespace

#if defined(__aarch64__) || defined(_M_ARM64)

cpu::Isa newestIsa() {
    return cpu::Isa::Neon;
}

#elifdef _WIN32

cpu::Isa newestIsa() {
    int leaf1[4] = {};
    __cpuid(leaf1, kFeatures);
    int leaf7[4] = {};
    __cpuidex(leaf7, kExtended, 0);
    const int ecx = leaf1[2];
    const int ebx = leaf7[1];
    // the operating system saves the vector registers only where XGETBV says so
    const std::uint64_t xcr0 = has(ecx, kOsxsave) ? _xgetbv(0) : 0;
    const bool ymm = (xcr0 & kYmmState) == kYmmState;
    const bool zmm = (xcr0 & kZmmState) == kZmmState;
    const bool avx2 = ymm && has(ecx, kAvx) && has(ecx, kFma) && has(ebx, kAvx2) && has(ebx, kBmi1) && has(ebx, kBmi2);
    const bool avx512 = avx2 && zmm && has(ebx, kAvx512F) && has(ebx, kAvx512Dq) && has(ebx, kAvx512Bw) && has(ebx, kAvx512Vl);
    if (avx512) {
        return cpu::Isa::Avx512;
    }
    return avx2 ? cpu::Isa::Avx2 : cpu::Isa::Sse42;
}

#else

cpu::Isa newestIsa() {
    // GCC's and Clang's checks ask the operating system whether it saves the registers, too
    __builtin_cpu_init();
    if (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512dq") && __builtin_cpu_supports("avx512bw") &&
        __builtin_cpu_supports("avx512vl")) {
        return cpu::Isa::Avx512;
    }
    if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") && __builtin_cpu_supports("bmi") &&
        __builtin_cpu_supports("bmi2")) {
        return cpu::Isa::Avx2;
    }
    return cpu::Isa::Sse42;
}

#endif

std::string isaName(cpu::Isa isa) {
#if defined(__aarch64__) || defined(_M_ARM64)
    static_cast<void>(isa);
    return "neon";
#else
    switch (isa) {
        case cpu::Isa::Sse42:
            return "sse42";
        case cpu::Isa::Avx2:
            return "avx2";
        case cpu::Isa::Avx512:
            return "avx512";
    }
    return "sse42";
#endif
}

std::expected<CpuLibrary, v3d::type::Failure> CpuLibrary::open(cpu::Isa isa) {
    return open(isa, file(isa));
}

std::expected<CpuLibrary, v3d::type::Failure> CpuLibrary::open(cpu::Isa isa, const boost::filesystem::path & at) {
    const std::string named = "the CPU library " + at.string();
#ifdef _WIN32
    void * handle = LoadLibraryW(at.c_str());
    if (handle == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(named + " cannot be loaded: " + std::system_category().message(error));
    }
    FARPROC found = GetProcAddress(static_cast<HMODULE>(handle), cpu::kModuleEntry);
    // a function's address converts to another function's type, which the table's entry is
    const auto entry = reinterpret_cast<cpu::ModuleEntry>(reinterpret_cast<void (*)()>(found));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    void * handle = dlopen(at.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(named + " cannot be loaded: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
    // POSIX defines the conversion of the object pointer dlsym returns to a function's
    const auto entry = reinterpret_cast<cpu::ModuleEntry>(dlsym(handle, cpu::kModuleEntry));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    // the object takes the handle here, so each refusal below unloads it
    CpuLibrary library(handle, entry == nullptr ? nullptr : entry());
    if (library.module_ == nullptr) {
        return v3d::type::fail(named + " exports no table of entry points");
    }
    if (library.module_->version != cpu::kModuleVersion) {
        return v3d::type::fail(named + " has a table of version " + std::to_string(library.module_->version) + ", not the version " +
            std::to_string(cpu::kModuleVersion) + " this build reads");
    }
    if (library.module_->isa != isa) {
        return v3d::type::fail(named + " is not the " + isaName(isa) + " library of this build");
    }
    return library;
}

CpuLibrary::CpuLibrary(void * handle, const cpu::Module * module) : handle_(handle), module_(module) {
}

CpuLibrary::~CpuLibrary() {
    close();
}

CpuLibrary::CpuLibrary(CpuLibrary && other) noexcept : handle_(std::exchange(other.handle_, nullptr)), module_(std::exchange(other.module_, nullptr)) {
}

CpuLibrary & CpuLibrary::operator=(CpuLibrary && other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, nullptr);
        module_ = std::exchange(other.module_, nullptr);
    }
    return *this;
}

void CpuLibrary::close() noexcept {
    if (handle_ == nullptr) {
        return;
    }
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle_));
#else
    dlclose(handle_);
#endif
    handle_ = nullptr;
    module_ = nullptr;
}

const cpu::Module & CpuLibrary::module() const {
    return *module_;
}

std::string CpuLibrary::path(cpu::Isa isa) {
    return file(isa).string();
}

};  // namespace v3d::moya::device
