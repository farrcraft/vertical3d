/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/ShadingSystem.h>

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Module.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/path.hpp>

namespace v3d::moya::osl {

std::expected<ShadingSystem, v3d::type::Failure> ShadingSystem::make(const Library & loaded) {
    const library::Module & module = loaded.module();
    library::internal::Shading * shading = module.create();
    if (shading == nullptr) {
        return v3d::type::fail("OSL could not make a shading system");
    }
    return ShadingSystem(&module, shading);
}

ShadingSystem::ShadingSystem(const library::Module * module, library::internal::Shading * shading) : module_(module), shading_(shading) {
}

ShadingSystem::~ShadingSystem() {
    close();
}

ShadingSystem::ShadingSystem(ShadingSystem && other) noexcept
    : module_(std::exchange(other.module_, nullptr)), shading_(std::exchange(other.shading_, nullptr)) {
}

ShadingSystem & ShadingSystem::operator=(ShadingSystem && other) noexcept {
    if (this != &other) {
        close();
        module_ = std::exchange(other.module_, nullptr);
        shading_ = std::exchange(other.shading_, nullptr);
    }
    return *this;
}

void ShadingSystem::close() noexcept {
    if (shading_ == nullptr) {
        return;
    }
    module_->destroy(shading_);
    shading_ = nullptr;
    module_ = nullptr;
}

std::expected<void, v3d::type::Failure> ShadingSystem::load(const std::string & name, const boost::filesystem::path & oso) {
    boost::filesystem::ifstream stream(oso, std::ios::binary);
    if (!stream) {
        return v3d::type::fail(oso.string() + " is not read");
    }
    const std::vector<char> text { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    if (const char * why = module_->load(shading_, name.c_str(), text.data(), text.size()); why != nullptr) {
        return v3d::type::fail(oso.string() + " is not loaded: " + why);
    }
    return {};
}

std::expected<Group, v3d::type::Failure> ShadingSystem::group(const std::string & shader, const std::vector<std::string> & outputs) {
    std::vector<const char *> names;
    names.reserve(outputs.size());
    for (const std::string & output : outputs) {
        names.push_back(output.c_str());
    }
    std::vector<std::uint32_t> floats(outputs.size(), 0U);
    std::string why;
    const library::Text failed = [](void * context, const char * text, std::size_t size) noexcept {
        static_cast<std::string *>(context)->assign(text, size);
    };
    library::internal::Group * made =
        module_->group(shading_, shader.c_str(), names.data(), static_cast<std::uint32_t>(names.size()), floats.data(), &why, failed);
    if (made == nullptr) {
        return v3d::type::fail(why.empty() ? shader + " makes no group" : why);
    }
    return Group(module_, shading_, made, floats);
}

};  // namespace v3d::moya::osl
