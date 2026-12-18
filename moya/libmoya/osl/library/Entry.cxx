/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/library/Description.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/internal/Group.h>
#include <moya/libmoya/osl/library/internal/Shaders.h>
#include <moya/libmoya/osl/library/internal/Shading.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <OSL/oslconfig.h>
#include <OpenImageIO/ustring.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <memory>
#include <string>
#include <string_view>

#ifdef _WIN32
#define MOYA_OSL_EXPORT extern "C" __declspec(dllexport)
#else
#define MOYA_OSL_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace v3d::moya::osl::library {

namespace {

/** What a call gives when it fails with no reason it can give. **/
constexpr const char * kUnknown = "the shading system failed with no reason it can give";

internal::Shading * create() noexcept {
    try {
        return new internal::Shading();  // NOLINT(cppcoreguidelines-owning-memory)
    } catch (const std::exception &) {
        return nullptr;
    }
}

internal::Shading * createOptix() noexcept {
    try {
        // OSL built without OptiX holds no operations as PTX, and compiles no group to it
        auto shading = std::make_unique<internal::Shading>(true);
        return shading->operations().empty() ? nullptr : shading.release();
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

std::uint32_t compile(const char * source, std::size_t size, const char * file, const char * headers, void * context, Text compiled, Text failed) noexcept {
    try {
        return internal::compile(source, size, file, headers, context, compiled, failed);
    } catch (const std::exception &) {
        failed(context, kUnknown, std::char_traits<char>::length(kUnknown));
        return 0;
    }
}

std::uint32_t query(const char * oso, std::size_t size, void * context, Read read, Text failed) noexcept {
    try {
        return internal::query(oso, size, context, read, failed);
    } catch (const std::exception &) {
        failed(context, kUnknown, std::char_traits<char>::length(kUnknown));
        return 0;
    }
}

internal::Group * group(internal::Shading * shading, const Description * description, Making * making) noexcept {
    try {
        std::expected<std::unique_ptr<internal::Group>, std::string> made = shading->group(*description, *making);
        if (!made) {
            making->failed(making->context, made.error().c_str(), made.error().size());
            return nullptr;
        }
        return made->release();
    } catch (const std::exception &) {
        making->failed(making->context, kUnknown, std::char_traits<char>::length(kUnknown));
        return nullptr;
    }
}

void endGroup(internal::Shading * /*shading*/, internal::Group * group) noexcept {
    delete group;  // NOLINT(cppcoreguidelines-owning-memory)
}

std::uint32_t execute(internal::Shading * shading, const internal::Group * group, const Point * point, const Services * services, const float * inputs,
    std::size_t count, float * out, std::size_t size) noexcept {
    try {
        return shading->execute(*group, *point, *services, inputs, count, out, size) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the PTX, then the callable's name
std::uint32_t program(internal::Shading * shading, const internal::Group * group, void * context, Text ptx, Text entry, std::uint32_t * groupdata) noexcept {
    try {
        if (!shading->optix() || group->ptx.empty()) {
            return 0U;
        }
        ptx(context, group->ptx.c_str(), group->ptx.size());
        entry(context, group->entry.c_str(), group->entry.size());
        *groupdata = group->groupdata;
        return 1U;
    } catch (const std::exception &) {
        return 0U;
    }
}

std::uint32_t operations(internal::Shading * shading, void * context, Text ptx) noexcept {
    try {
        const std::string text = shading->operations();
        if (text.empty()) {
            return 0U;
        }
        ptx(context, text.c_str(), text.size());
        return 1U;
    } catch (const std::exception &) {
        return 0U;
    }
}

std::uint32_t services(internal::Shading * shading, void * context, Text ptx) noexcept {
    const std::string_view text = shading->services();
    if (text.empty()) {
        return 0U;
    }
    ptx(context, text.data(), text.size());
    return 1U;
}

std::uint64_t hash(const char * text, std::size_t size) noexcept {
    try {
        return size == 0U ? 0U : OSL::ustring(std::string_view(text, size)).hash();
    } catch (const std::exception &) {
        return 0U;
    }
}

};  // namespace

};  // namespace v3d::moya::osl::library

/** This library's table, which libmoya reads when it loads it. **/
MOYA_OSL_EXPORT const v3d::moya::osl::library::Module * moya_osl_module() {
    static const v3d::moya::osl::library::Module module { .version = v3d::moya::osl::library::kModuleVersion,
        .create = &v3d::moya::osl::library::create,
        .destroy = &v3d::moya::osl::library::destroy,
        .load = &v3d::moya::osl::library::load,
        .compile = &v3d::moya::osl::library::compile,
        .query = &v3d::moya::osl::library::query,
        .group = &v3d::moya::osl::library::group,
        .endGroup = &v3d::moya::osl::library::endGroup,
        .execute = &v3d::moya::osl::library::execute,
        .createOptix = &v3d::moya::osl::library::createOptix,
        .program = &v3d::moya::osl::library::program,
        .operations = &v3d::moya::osl::library::operations,
        .services = &v3d::moya::osl::library::services,
        .hash = &v3d::moya::osl::library::hash };
    return &module;
}
