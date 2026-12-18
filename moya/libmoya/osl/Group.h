/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Origin.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

/**
 * A group of shaders OSL compiled, ended when this object ends. Moving one moves the group with
 * it. The shading system that made it outlives it, held by the group when it was made through
 * ShadingSystem::made().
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
     * @param inputs the floats of its inputs together
     **/
    Group(const library::Module * module, library::internal::Shading * shading, library::internal::Group * group,
        const std::vector<std::uint32_t> & floats, std::uint32_t inputs = 0);

    ~Group();
    Group(const Group &) = delete;
    Group & operator=(const Group &) = delete;
    Group(Group && other) noexcept;
    Group & operator=(Group && other) noexcept;

    /** The floats each output holds, in the order the outputs were named. **/
    const std::vector<std::uint32_t> & floats() const;

    /**
     * 1 for each output of integers and 0 for each of floats, in the order of floats(). A group's
     * closures and a displacement's change to P are of floats.
     **/
    const std::vector<std::uint32_t> & integers() const {
        return integers_;
    }

    /** 1 for each float of the group's inputs held as an integer, and 0 for each other. **/
    const std::vector<std::uint32_t> & integerInputs() const {
        return integerInputs_;
    }

    /**
     * What the group was made of, or null when a shader it was made of has no text the shading
     * system kept.
     **/
    const boost::shared_ptr<const Origin> & origin() const {
        return origin_;
    }

    /** The floats of every output together. **/
    std::size_t size() const;

    /** The floats of the group's inputs together, laid out as Input says. **/
    std::uint32_t inputs() const {
        return inputs_;
    }

    /**
     * The name of each attribute the group reads of the point with no object named, as OSL's
     * optimiser finds them.
     **/
    const std::vector<std::string> & attributes() const {
        return attributes_;
    }

    /** Whether the group reads attributes whose names are known only while it runs. **/
    bool unknownAttributes() const {
        return unknown_;
    }

    /** The name of each texture the group reads, as OSL's optimiser finds them. **/
    const std::vector<std::string> & textures() const {
        return textures_;
    }

    /** Whether the group reads textures whose names are known only while it runs. **/
    bool unknownTextures() const {
        return unknownTextures_;
    }

    /** The description the group was made from, as textOf() gives it. **/
    const std::string & text() const {
        return text_;
    }

    /** Whether the group reads closures and needs an emission closure, so it may emit. **/
    bool emits() const {
        return emits_;
    }

    /** Whether the group reads closures and needs a medium closure, so it may give a medium. **/
    bool encloses() const {
        return encloses_;
    }

    /**
     * Whether the group reads closures and needs a subsurface closure, so a path may walk the
     * medium below its surface.
     **/
    bool subsurfaces() const {
        return subsurfaces_;
    }

    /**
     * Runs the group at a point, which reaches the services while it runs, from the values of its
     * inputs there. Many threads may run one group at once.
     *
     * @param inputs the floats of the group's inputs, as many as inputs() gives
     * @return the floats of each output, one output after another, or why OSL did not run it
     **/
    [[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> run(const library::Point & point, const library::Services & services,
        std::span<const float> inputs = {}) const;

    /**
     * Runs the group as run() does, and writes the floats of its outputs to out.
     *
     * @return whether the group ran: false, writing nothing, when OSL did not run it, the inputs
     *         are not as many as inputs() gives, or out holds fewer floats than size() gives
     **/
    bool run(const library::Point & point, const library::Services & services, std::span<const float> inputs, std::span<float> out) const noexcept;

    /**
     * What the group compiled to, when a shading system for OptiX made it.
     *
     * @return the program, or why there is none: a shading system for the CPU made the group
     **/
    [[nodiscard]] std::expected<Program, v3d::type::Failure> program() const;

    /** Keeps what the group needs alive for as long as the group lives. **/
    void keep(boost::shared_ptr<const void> held);

    /** Takes what OSL's optimiser found the group reads. **/
    void reads(std::vector<std::string> attributes, bool unknown);

    /** Takes what OSL's optimiser found of the textures the group reads. **/
    void readsTextures(std::vector<std::string> textures, bool unknown);

    /** Takes the text of the description the group was made from. **/
    void describe(std::string text);

    /** Takes whether the group may emit. **/
    void mayEmit(bool emits);

    /** Takes whether the group may give a medium. **/
    void mayEnclose(bool encloses);

    /** Takes whether a path may walk the medium below the group's surface. **/
    void maySubsurface(bool subsurfaces);

    /** Takes which of its outputs and which floats of its inputs hold integers. **/
    void holdsIntegers(std::vector<std::uint32_t> integers, std::vector<std::uint32_t> inputs);

    /** Takes what the group was made of. **/
    void madeOf(boost::shared_ptr<const Origin> origin);

 private:
    /** Ends the group, if this object still holds it. **/
    void close() noexcept;

    const library::Module * module_ { nullptr };
    library::internal::Shading * shading_ { nullptr };
    library::internal::Group * group_ { nullptr };
    std::vector<std::uint32_t> floats_;
    std::uint32_t inputs_ { 0 };
    std::vector<std::string> attributes_;
    bool unknown_ { false };
    std::vector<std::string> textures_;
    bool unknownTextures_ { false };
    std::string text_;
    bool emits_ { false };
    bool encloses_ { false };
    bool subsurfaces_ { false };
    std::vector<std::uint32_t> integers_;
    std::vector<std::uint32_t> integerInputs_;
    boost::shared_ptr<const Origin> origin_;

    /** Ended after the group. **/
    boost::shared_ptr<const void> held_;
};

};  // namespace v3d::moya::osl
