/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/integrate/internal/structures/Tables.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/internal/structures/Source.h>
#include <moya/libmoya/light/Lights.h>
#include <moya/libmoya/osl/Groups.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/libmoya/view/Tracing.h>
#include <moya/libmoya/volume/Volumes.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::moya::colour {
class Config;
};  // namespace v3d::moya::colour

namespace v3d::moya::integrate::internal::structures {

/**
 * What a render traces and shades: the hierarchies, the surfaces, the volumes, the textures, the
 * lights and the pixel filter, each kept where a version's edits leave it as it was. The device,
 * the configuration and the source's own surroundings outlive it.
 *
 * Each structure is built on the device that renders, for its kernels to read. Host work runs on
 * the CPU, and the lights read the surfaces and volumes as they are made. On a device that is not
 * its own host, those two are built on the host as well.
 **/
class Builder final {
 public:
    Builder(device::Device & device, const colour::Config & config, const boost::shared_ptr<log::Logger> & logger, std::unique_ptr<Source> source);

    /**
     * Brings every structure up to the scene's version, and records what each rebuilt and the
     * seconds each took, as the laps after it.
     *
     * @param built whether a version was built before, from which the scene's changes are read
     **/
    void build(const scene::Scene & scene, bool built, std::uint64_t version, Built & record, const std::function<double()> & lap);

    /** Records how many of each structure the last build made. **/
    void counted(Built & record) const;

    /** The prototypes the structures were built from. **/
    const geometry::Prototypes & prototypes() const {
        return source_->prototypes();
    }

    /**
     * Each structure, as the last build left it.
     *
     * @throws std::logic_error before the first build
     **/
    const view::Tracing & tracing() const;
    const geometry::Surfaces & surfaces() const;
    const volume::Volumes & volumes() const;
    const texture::Textures & textures() const;
    const light::Lights & lights() const;
    const film::Filter & filter() const;

    /**
     * The render's labels, which its light path expressions are read under and its OSL groups'
     * closures carry: the lights' groups, then each label the expressions name besides, as
     * lpe::labelsOf() gives them.
     *
     * @throws std::logic_error before the first build
     **/
    const std::vector<std::string> & labels() const;

    /**
     * The scene's groups of OSL shaders as the CPU runs them, or null when the scene has none or
     * the device is not its own host. A device that is not runs no OSL, and each group gives its
     * outputs' defaults there. A shader's trace() traces through the CPU's traversal.
     **/
    const osl::Groups * groups() const;

    /** The tables kernel code reads, which no build changes. **/
    const Tables & tables() const {
        return tables_;
    }

 private:
    /**
     * Brings the host's own surfaces and volumes up to the prototypes, on a device that is not its
     * own host, and holds none on one that is. The surfaces are made again when the device's were.
     **/
    void hostCopies(const geometry::Prototypes & made, bool madeSurfaces);

    /**
     * Makes the groups of OSL shaders groups() gives, after the surfaces, the traversal and the
     * textures. On a device that runs no OSL it makes none, and records each material that needs
     * OSL in the record's withoutOsl. The log names each such material the first time a build of
     * this builder records it.
     **/
    void groupsOf(const scene::Scene & scene, const geometry::Prototypes & made, Built & record);

    /**
     * Gathers the labels labels() gives from the names of the lights' groups, and gives them to
     * the groups of OSL shaders.
     **/
    void labelled(const scene::Scene & scene, const std::vector<std::string> & groups);

    device::Device & device_;
    const colour::Config & config_;
    boost::shared_ptr<log::Logger> logger_;
    std::unique_ptr<Source> source_;
    Tables tables_;

    std::optional<view::Tracing> tracing_;
    std::optional<geometry::Surfaces> surfaces_;
    std::optional<volume::Volumes> volumes_;
    std::optional<geometry::Surfaces> hostSurfaces_;
    std::optional<volume::Volumes> hostVolumes_;
    std::optional<texture::Textures> textures_;
    std::optional<light::Lights> lights_;
    std::optional<film::Filter> filter_;
    std::optional<osl::Groups> groups_;
    std::vector<std::string> labels_;
    std::set<std::string> warnedOsl_;
};

};  // namespace v3d::moya::integrate::internal::structures
