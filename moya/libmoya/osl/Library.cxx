/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Library.h>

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
#include <moya/libmoya/osl/library/Module.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::osl {

namespace {

boost::filesystem::path file() {
#ifdef _WIN32
    const char * extension = ".dll";
#elifdef __APPLE__
    const char * extension = ".dylib";
#else
    const char * extension = ".so";
#endif
    return runtimeDirectory() / (std::string("moya_osl") + extension);
}

};  // namespace

std::expected<Library, v3d::type::Failure> Library::open() {
    return open(file());
}

std::expected<Library, v3d::type::Failure> Library::open(const boost::filesystem::path & at) {
    const std::string named = "the OSL library " + at.string();
#ifdef _WIN32
    // OSL's libraries are beside moya_osl, which may not be the executable's directory, so the
    // libraries it imports are looked for in its own directory first
    void * handle = LoadLibraryExW(at.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (handle == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(named + " cannot be loaded: " + std::system_category().message(error));
    }
    FARPROC found = GetProcAddress(static_cast<HMODULE>(handle), library::kModuleEntry);
    // a function's address converts to another function's type, which the table's entry is
    const auto entry = reinterpret_cast<library::ModuleEntry>(reinterpret_cast<void (*)()>(found));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    void * handle = dlopen(at.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(named + " cannot be loaded: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
    // POSIX defines the conversion of the object pointer dlsym returns to a function's
    const auto entry = reinterpret_cast<library::ModuleEntry>(dlsym(handle, library::kModuleEntry));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    // the object takes the handle here, so each refusal below unloads it
    Library loaded(handle, entry == nullptr ? nullptr : entry());
    if (loaded.module_ == nullptr) {
        return v3d::type::fail(named + " exports no table of entry points");
    }
    if (loaded.module_->version != library::kModuleVersion) {
        return v3d::type::fail(named + " has a table of version " + std::to_string(loaded.module_->version) + ", not the version " +
            std::to_string(library::kModuleVersion) + " this build reads");
    }
    return loaded;
}

const std::expected<Library, v3d::type::Failure> & Library::installed() {
    static const std::expected<Library, v3d::type::Failure> library = open();
    return library;
}

Library::Library(void * handle, const library::Module * module) : handle_(handle), module_(module) {
}

Library::~Library() {
    close();
}

Library::Library(Library && other) noexcept : handle_(std::exchange(other.handle_, nullptr)), module_(std::exchange(other.module_, nullptr)) {
}

Library & Library::operator=(Library && other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, nullptr);
        module_ = std::exchange(other.module_, nullptr);
    }
    return *this;
}

void Library::close() noexcept {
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

const library::Module & Library::module() const {
    return *module_;
}

std::uint64_t Library::hash(std::string_view text) const {
    return module_->hash(text.data(), text.size());
}

std::string Library::path() {
    return file().string();
}

boost::filesystem::path Library::headers() {
    return runtimeDirectory() / "osl" / "stdosl.h";
}

};  // namespace v3d::moya::osl
