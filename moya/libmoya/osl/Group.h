/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

namespace v3d::moya::osl {

/**
 * A group of shaders OSL compiled, ended when this object ends. Moving one moves the group with
 * it. The shading system that made it outlives it.
 **/
class Group final {
 public:
    /**
     * Takes a group ShadingSystem::group() made.
     *
     * @param module the table of the library that made it
     * @param shading the shading system that made it
     * @param group the group
     * @param floats the floats each of its outputs holds
     **/
    Group(const library::Module * module, library::internal::Shading * shading, library::internal::Group * group,
        const std::vector<std::uint32_t> & floats);

    ~Group();
    Group(const Group &) = delete;
    Group & operator=(const Group &) = delete;
    Group(Group && other) noexcept;
    Group & operator=(Group && other) noexcept;

    /** The floats each output holds, in the order the outputs were named. **/
    const std::vector<std::uint32_t> & floats() const;

    /** The floats of every output together. **/
    std::size_t size() const;

    /**
     * Runs the group at a point, which reaches the services while it runs. Many threads may run
     * one group at once.
     *
     * @return the floats of each output, one output after another, or why OSL did not run it
     **/
    [[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> run(const library::Point & point, const library::Services & services) const;

 private:
    /** Ends the group, if this object still holds it. **/
    void close() noexcept;

    const library::Module * module_ { nullptr };
    library::internal::Shading * shading_ { nullptr };
    library::internal::Group * group_ { nullptr };
    std::vector<std::uint32_t> floats_;
};

};  // namespace v3d::moya::osl
