/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/hip/internal/Runtime.h>

#include <hip/hip_runtime_api.h>

#include <api/type/Failure.h>

#include <expected>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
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

/** HIP's version is its major, a two-digit minor and a five-digit patch, run together. **/
constexpr int kMajor = 10000000;
constexpr int kMinor = 100000;

/** The driver's HIP 7 and then its HIP 6, or HIP 7 by the name its library gives itself. **/
#ifdef _WIN32
constexpr const char * kUsual[] = { "amdhip64_7.dll", "amdhip64_6.dll" };
#else
constexpr const char * kUsual[] = { "libamdhip64.so.7" };
#endif

#ifdef _WIN32

/** A file of the system's directory, where a driver installs its runtime. **/
boost::filesystem::path placed(const boost::filesystem::path & /*directory*/, const boost::filesystem::path & name) {
    std::wstring system(MAX_PATH, L'\0');
    system.resize(GetSystemDirectoryW(system.data(), static_cast<UINT>(system.size())));
    return boost::filesystem::path(system) / name;
}

#else

/** A file beside the HIP library, or the name alone where there is none. **/
boost::filesystem::path placed(const boost::filesystem::path & directory, const boost::filesystem::path & name) {
    boost::system::error_code ignored;
    return boost::filesystem::exists(directory / name, ignored) ? directory / name : name;
}

#endif

};  // namespace

std::vector<boost::filesystem::path> Runtime::wanted(const boost::filesystem::path & directory) {
    std::vector<boost::filesystem::path> out;
    boost::filesystem::ifstream list(directory / kList);
    for (std::string line; std::getline(list, line);) {
        if (!line.empty()) {
            out.emplace_back(line);
        }
    }
    if (out.empty()) {
        out.assign(std::begin(kUsual), std::end(kUsual));
    }
    for (boost::filesystem::path & each : out) {
        if (!each.has_parent_path()) {
            each = placed(directory, each);
        }
    }
    return out;
}

std::expected<Runtime, v3d::type::Failure> Runtime::first(const std::vector<boost::filesystem::path> & files, const Runs & runs) {
    std::string reasons;
    for (const boost::filesystem::path & file : files) {
        const std::string before = (reasons.empty() ? "" : "; ") + file.string() + ": ";
        const std::expected<Runtime, v3d::type::Failure> runtime = load(file);
        if (!runtime) {
            reasons += before + runtime.error().reason;
            continue;
        }
        int devices = 0;
        if (runtime->deviceCount(&devices) != hipSuccess || devices == 0) {
            reasons += before + "it finds no GPU";
            continue;
        }
        std::string refusals;
        for (int index = 0; index < devices; ++index) {
            hipDevice_t device = 0;
            std::expected<void, v3d::type::Failure> run {};
            if (const hipError_t result = runtime->device(&device, index); result != hipSuccess) {
                run = runtime->failed("finding GPU " + std::to_string(index), result);
            } else {
                run = runs(*runtime, device);
            }
            if (run) {
                return runtime;
            }
            refusals += (refusals.empty() ? "" : ", and ") + run.error().reason;
        }
        reasons += before + refusals;
    }
    return v3d::type::fail("no HIP runtime renders: " + reasons);
}

int Runtime::major() const {
    return version / kMajor;
}

std::string Runtime::name() const {
    return file.filename().string() + " " + std::to_string(major()) + "." + std::to_string(version % kMajor / kMinor) + "." +
        std::to_string(version % kMinor);
}

std::unexpected<v3d::type::Failure> Runtime::failed(const std::string & doing, hipError_t result) const {
    return std::unexpected(v3d::type::Failure { .reason = doing + ": " + errorString(result) });
}

std::expected<void *, v3d::type::Failure> Runtime::open(const boost::filesystem::path & named) {
#ifdef _WIN32
    // A path is searched from its own directory, so that the runtime finds the libraries it loads
    // beside it. Windows searches there only for a path written with backslashes.
    const std::wstring path = boost::filesystem::path(named).make_preferred().wstring();
    void * library = LoadLibraryExW(path.c_str(), nullptr, path.find(L'\\') == std::wstring::npos ? 0 : LOAD_WITH_ALTERED_SEARCH_PATH);
    if (library == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail("it does not load: " + std::system_category().message(error));
    }
#else
    void * library = dlopen(named.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail("it does not load: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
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
        return v3d::type::fail(std::string("it has no ") + name);
    }
    return {};
}

std::expected<Runtime, v3d::type::Failure> Runtime::load(const boost::filesystem::path & named) {
    const std::expected<void *, v3d::type::Failure> library = open(named);
    if (!library) {
        return std::unexpected(library.error());
    }
    Runtime out;
    void * const from = *library;
    const std::expected<void, v3d::type::Failure> found = resolve(from, "hipInit", out.init)
        .and_then([&] { return resolve(from, "hipGetDeviceCount", out.deviceCount); })
        .and_then([&] { return resolve(from, "hipDeviceGet", out.device); })
        .and_then([&] { return resolve(from, "hipSetDevice", out.current); })
        .and_then([&] { return resolve(from, "hipDeviceGetName", out.deviceName); })
        .and_then([&] { return resolve(from, "hipGetDevicePropertiesR0600", out.properties); })
        .and_then([&] { return resolve(from, "hipRuntimeGetVersion", out.runtimeVersion); })
        .and_then([&] { return resolve(from, "hipDriverGetVersion", out.driverVersion); })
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
        return out.failed("it does not start", started);
    }
    if (const hipError_t result = out.runtimeVersion(&out.version); result != hipSuccess) {
        return out.failed("it gives no version", result);
    }
    return out;
}

};  // namespace v3d::moya::device::hip::internal
