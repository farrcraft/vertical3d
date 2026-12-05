/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Kind.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::scene {

/**
 * The kinds a scene's objects can be. A kind is reached by its index, which a handle holds.
 **/
class Schema final {
 public:
    /**
     * Add a kind, after checking each declaration.
     *
     * @return its index
     * @throws std::invalid_argument when the kind or a parameter has no name, or two share a
     *         name. Also when a fallback's type, count or string breaks its declaration, or a
     *         parameter that is not a string has choices. Also when a handle parameter has no
     *         targets, or one that is no kind added before
     **/
    std::uint32_t add(const Kind & kind);

    /**
     * @throws std::out_of_range when there is no such kind
     **/
    const Kind & kind(std::uint32_t index) const;

    /** The index of a kind by its name. **/
    std::optional<std::uint32_t> find(const std::string & name) const;

    /**
     * The value a parameter of a kind takes until a client sets it.
     *
     * @throws std::out_of_range when there is no such kind, or the kind has no such parameter
     **/
    const Value & fallback(const std::string & kind, const std::string & parameter) const;

    std::uint32_t size() const noexcept;

    /** The category of a kind, or Category::Other for an index that names no kind. **/
    Category category(std::uint32_t index) const noexcept;

    /** The names of the kinds of a category, in the order they were added. **/
    std::vector<std::string> named(Category category) const;

    /**
     * Whether a declaration is one add() takes for a kind's parameter, and a scene takes for a
     * primvar. It needs a name, a fallback of its type that it admits, choices only for a string,
     * and targets that are kinds added before for a handle and only for a handle.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> validate(const Declaration & declaration) const;

    /**
     * Whether an object of a kind can declare a primvar: the kind holds primvars, none of its
     * parameters has the primvar's name, and validate() takes the declaration.
     *
     * @throws std::out_of_range when there is no such kind
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> admits(std::uint32_t kind, const Declaration & primvar) const;

 private:
    std::vector<Kind> kinds_;
};

};  // namespace v3d::moya::scene
