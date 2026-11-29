/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/scene/Schema.h>

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Value.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::moya::scene {

std::expected<void, v3d::type::Failure> Schema::validate(const Declaration & declaration) const {
    if (declaration.name.empty()) {
        return v3d::type::fail("a parameter with no name");
    }
    if (declaration.fallback.type() != declaration.type) {
        return v3d::type::fail("parameter " + declaration.name + " is a " + name(declaration.type) + " with a fallback of type " +
            name(declaration.fallback.type()));
    }
    if (!declaration.choices.empty() && declaration.type != Type::String) {
        return v3d::type::fail("parameter " + declaration.name + " has choices but is not a string");
    }
    if (std::expected<void, v3d::type::Failure> fits = declaration.admits(declaration.fallback); !fits) {
        return fits;
    }
    if (declaration.type != Type::Handle) {
        if (!declaration.targets.empty()) {
            return v3d::type::fail("parameter " + declaration.name + " names a kind but is not a handle");
        }
        return {};
    }
    if (declaration.targets.empty()) {
        return v3d::type::fail("handle parameter " + declaration.name + " names no kind of object");
    }
    for (const std::string & target : declaration.targets) {
        if (!find(target)) {
            return v3d::type::fail("parameter " + declaration.name + " names no kind of object: " + target);
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> Schema::admits(std::uint32_t kind, const Declaration & primvar) const {
    const Kind & holder = this->kind(kind);
    if (!holder.primvars) {
        return v3d::type::fail("a " + holder.name + " holds no primvars");
    }
    for (const Declaration & declared : holder.parameters) {
        if (declared.name == primvar.name) {
            return v3d::type::fail("primvar " + primvar.name + " is a parameter of a " + holder.name);
        }
    }
    return validate(primvar);
}

std::uint32_t Schema::add(const Kind & kind) {
    if (kind.name.empty()) {
        throw std::invalid_argument("a kind with no name");
    }
    if (find(kind.name)) {
        throw std::invalid_argument("two kinds named " + kind.name);
    }
    for (std::size_t i = 0; i < kind.parameters.size(); ++i) {
        if (const std::expected<void, v3d::type::Failure> valid = validate(kind.parameters[i]); !valid) {
            throw std::invalid_argument(valid.error().reason);
        }
        for (std::size_t before = 0; before < i; ++before) {
            if (kind.parameters[before].name == kind.parameters[i].name) {
                throw std::invalid_argument("kind " + kind.name + " has two parameters named " + kind.parameters[i].name);
            }
        }
    }
    kinds_.push_back(kind);
    return static_cast<std::uint32_t>(kinds_.size() - 1);
}

const Kind & Schema::kind(std::uint32_t index) const {
    return kinds_.at(index);
}

std::optional<std::uint32_t> Schema::find(const std::string & name) const {
    for (std::size_t i = 0; i < kinds_.size(); ++i) {
        if (kinds_[i].name == name) {
            return static_cast<std::uint32_t>(i);
        }
    }
    return std::nullopt;
}

const Value & Schema::fallback(const std::string & kind, const std::string & parameter) const {
    const std::optional<std::uint32_t> index = find(kind);
    if (!index) {
        throw std::out_of_range("the schema has no kind " + kind);
    }
    for (const Declaration & declaration : kinds_[*index].parameters) {
        if (declaration.name == parameter) {
            return declaration.fallback;
        }
    }
    throw std::out_of_range("a " + kind + " has no parameter " + parameter);
}

std::uint32_t Schema::size() const noexcept {
    return static_cast<std::uint32_t>(kinds_.size());
}

Category Schema::category(std::uint32_t index) const noexcept {
    return index < kinds_.size() ? kinds_[index].category : Category::Other;
}

std::vector<std::string> Schema::named(Category category) const {
    std::vector<std::string> out;
    for (const Kind & kind : kinds_) {
        if (kind.category == category) {
            out.push_back(kind.name);
        }
    }
    return out;
}

};  // namespace v3d::moya::scene
