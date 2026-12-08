/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/internal/Shading.h>

#include <cstddef>
#include <exception>

#ifdef _WIN32
#define MOYA_OSL_EXPORT extern "C" __declspec(dllexport)
#else
#define MOYA_OSL_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace v3d::moya::osl::library {

namespace {

/** What load() returns when it fails with no reason it can give. **/
constexpr const char * kUnknown = "the shading system failed with no reason it can give";

internal::Shading * create() noexcept {
    try {
        return new internal::Shading();  // NOLINT(cppcoreguidelines-owning-memory)
    } catch (const std::exception &) {
        return nullptr;
    }
}

void destroy(internal::Shading * shading) noexcept {
    delete shading;  // NOLINT(cppcoreguidelines-owning-memory)
}

const char * load(internal::Shading * shading, const char * name, const char * oso, std::size_t size) noexcept {
    try {
        return shading->load(name, oso, size);
    } catch (const std::exception &) {
        return kUnknown;
    }
}

};  // namespace

};  // namespace v3d::moya::osl::library

/** This library's table, which libmoya reads when it loads it. **/
MOYA_OSL_EXPORT const v3d::moya::osl::library::Module * moya_osl_module() {
    static const v3d::moya::osl::library::Module module { .version = v3d::moya::osl::library::kModuleVersion,
        .create = &v3d::moya::osl::library::create,
        .destroy = &v3d::moya::osl::library::destroy,
        .load = &v3d::moya::osl::library::load };
    return &module;
}
