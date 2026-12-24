/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/geometry/Geometry.h>
#include <moya/libmoya/geometry/Group.h>
#include <moya/libmoya/geometry/internal/Displaced.h>
#include <moya/libmoya/geometry/internal/Piece.h>
#include <moya/libmoya/geometry/internal/Primvars.h>
#include <moya/libmoya/geometry/internal/Programs.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/subdivision/Surface.h>
#include <moya/libmoya/geometry/subdivision/Tessellation.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Sampled.h>
#include <moya/libmoya/kernel/surface/Instance.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/volume/Volume.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/volume/Grid.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/mat4x4.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::colour {
class Config;
};  // namespace v3d::colour

namespace v3d::moya::device {
class CpuDevice;
};  // namespace v3d::moya::device

namespace v3d::moya::geometry {
class Cache;
};  // namespace v3d::moya::geometry

namespace v3d::moya::geometry::internal {

/**
 * A walk down the scene's instances from the world, which gathers every prototype a chain of
 * instances reaches. gather() makes one and gives back what it gathered.
 **/
class Walk final {
 public:
    /**
     * A walk that places what a cache holds and keeps what it makes there, if it has one. It runs
     * displacement on the device, by the colour configuration.
     **/
    Walk(device::CpuDevice & device, const v3d::colour::Config & config, const scene::Scene & scene, const boost::shared_ptr<log::Logger> & logger, Cache * cache);

    /** Gathers what the world's instances reach, and gives it up. **/
    Prototypes take();

 private:
    /** How many of each of the prototypes' values were held at a point of the walk. **/
    struct Mark {
        std::size_t points { 0 };
        std::size_t widths { 0 };
        std::size_t quadrics { 0 };
        std::size_t controls { 0 };
        std::size_t ends { 0 };
        std::size_t times { 0 };
        std::size_t faces { 0 };
        std::size_t primvars { 0 };
        std::size_t primvarValues { 0 };
        std::size_t reports { 0 };
    };

    /** A subdivision surface waiting to be cut, and its index among the geometries. **/
    struct Uncut {
        scene::Handle handle;
        std::uint32_t index;
        subdivision::Surface surface;
    };

    /**
     * The instances of each group by the group's index, in the order of their own indices. An
     * instance whose group is removed is in neither its group nor the world.
     **/
    static std::map<std::uint32_t, std::vector<scene::Handle>> byGroup(const scene::Scene & scene);

    /** Reports a message once, however many instances meet it. **/
    void report(const std::string & message);

    /** The instances a group holds, or the world for a handle that names none. **/
    Group members(const scene::Handle & group);

    /**
     * Gathers an instance a group holds, and gives its index, or nothing when it is left out. An
     * instance of a volume is kept among the instances but gives nothing, since no hierarchy is
     * built over it.
     **/
    std::optional<std::uint32_t> instance(const scene::Handle & handle, const scene::Handle & holder);

    /**
     * Places each light with a shape through an instance in the world, after every other, as
     * gather() says.
     **/
    void lights();

    /**
     * The index among the geometries of a light's shape, in the light's own space, made once or
     * placed from the cache.
     **/
    std::uint32_t lightShape(const scene::Handle & handle);

    /** The index of a group among the groups, gathered once. **/
    std::uint32_t group(const scene::Handle & handle);

    /** The index of a material among the prototypes', gathered once from its surface node. **/
    std::uint32_t material(const scene::Handle & handle);

    /**
     * An instance's list of materials, each by its index among the prototypes', or kNoMaterial for
     * one that is null or was removed. Empty when it names none.
     **/
    std::vector<std::uint32_t> materials(const scene::Handle & handle);

    /**
     * The slot of each face of a mesh or a subdivision surface, or none where every face is in slot
     * 0. A count of slots that is not that of its faces is reported, and puts every face there.
     **/
    std::vector<std::uint32_t> faceSlots(const scene::Handle & handle);

    /**
     * Gives each mesh and subdivision surface among the geometries the slots of its triangles.
     * They are read from the scene at every gather and never kept, so an edit of them makes no
     * geometry again.
     **/
    void placeSlots();

    /**
     * The index of a geometry among the geometries, gathered once or placed from the cache, or
     * nothing when it is left out.
     **/
    std::optional<std::uint32_t> geometry(const scene::Handle & handle, const std::string & kind);

    /** How many of each value the prototypes hold now. **/
    Mark marked() const;

    /** A geometry moved from where one mark holds its values to where another does. **/
    static Geometry shifted(Geometry geometry, const Mark & from, const Mark & to);

    /** The values a geometry was made of since a mark, apart from every other geometry's. **/
    Piece pieceOf(std::uint32_t index, const Mark & mark) const;

    /** Appends a piece's values to the prototypes, and gives its geometry where they now lie. **/
    Geometry place(const Piece & piece);

    /**
     * The index of a mesh among the geometries, cut once, or nothing when its faces cannot be
     * cut from its points and indices.
     **/
    std::optional<std::uint32_t> mesh(const scene::Handle & handle);

    /** The index of a point cloud among the geometries, gathered once. **/
    std::uint32_t cloud(const scene::Handle & handle);

    /** The index of a quadric among the geometries, gathered once. **/
    std::uint32_t quadric(const scene::Handle & handle);

    /**
     * The index of a subdivision surface among the geometries, or nothing when OpenSubdiv cannot
     * refine its topology. It is cut into triangles once every instance is gathered.
     **/
    std::optional<std::uint32_t> subdivision(const scene::Handle & handle);

    /** Cuts every subdivision surface the instances reach, each where it is nearest the camera. **/
    void cutSurfaces();

    /**
     * Where a subdivision surface is placed, and the instance whose materials its chain takes
     * there, by its place among the prototypes', or kNoInstance.
     **/
    struct Placement {
        glm::mat4 transform { 1.0F };
        std::uint32_t naming { kernel::surface::kNoInstance };
    };

    /**
     * Each subdivision surface's placement nearest a camera, by its index among the geometries:
     * the one that brings its points' box, grown by its displacement bound, nearest the camera.
     **/
    std::map<std::uint32_t, Placement> nearest(const kernel::camera::Camera & camera) const;

    /** The displacement of a material among the prototypes', when it displaces, or none. **/
    const material::Compiled * displacementOf(std::uint32_t material);

    /** The displacement each face of a subdivision surface takes from its slot's material. **/
    Displaced displacedOf(const Uncut & uncut, const Placement & placement);

    /**
     * Moves the points a subdivision surface was cut into, at every sample, each place by the
     * displacement of the face it lies on, as Displace.h says. Each sample moves along its own
     * limit normals, and its tangent at the first sample laid flat against them. A displacement
     * longer than the surface's bound is held to it, and reported. A place on a face that takes no
     * displacement stays where it is. One that faces share takes the point its first face gives it.
     *
     * @param mark where the surface's values begin among the prototypes'
     **/
    void displace(const Uncut & uncut, const subdivision::Tessellation & tessellation, const Displaced & displaced, const glm::mat4 & placement, const Mark & mark);

    /**
     * The index of curves among the geometries, cut once, or nothing when they cannot be cut into
     * segments.
     **/
    std::optional<std::uint32_t> curves(const scene::Handle & handle);

    /**
     * Appends the primvars shading reads of a geometry's object, `N` and `Cs`, each spread over
     * the geometry's primitives by a function of its interpolation, its values and its floats per
     * value. A primvar the function refuses, or one of another width than three, is reported and
     * left out.
     **/
    void addPrimvars(const scene::Handle & handle, Geometry & geometry,
        const std::function<std::expected<Spread, v3d::type::Failure>(scene::Interpolation, const std::vector<float> &, std::size_t)> & spread);

    /** Appends one primvar of a geometry, already spread. **/
    void addPrimvar(Geometry & geometry, std::uint32_t name, std::uint32_t components, const Spread & spread, const std::optional<std::string> & space);

    /**
     * Where values are held from first, count for each of a list of samples' times, which the
     * prototypes keep when there is more than one.
     **/
    kernel::geometry::Sampled sampled(std::size_t first, std::size_t count, const std::vector<float> & times);

    /** Every group a group holds, directly or through another group. **/
    const std::set<std::uint32_t> & held(std::uint32_t group);

    /** Reports each instance of a group that a chain of a depth would place too deep. **/
    void deepen(const Group & group, std::uint32_t depth);

    /** A volume's fields: the name its shader reads each by, and its grid among the grids. **/
    struct Fields {
        scene::Handle handle;
        std::vector<std::pair<std::string, std::uint32_t>> named;
    };

    /**
     * The index of a volume's fields among those gathered, read once, or nothing when one of its
     * grids cannot be read. A volume that names fewer names than fields, or more, reads as many as
     * it names both of, and is reported.
     **/
    std::optional<std::uint32_t> volume(const scene::Handle & handle);

    /**
     * The index of a field's grid among the prototypes' grids, read once a gather or placed from
     * the cache, or nothing when it cannot be read, which is reported.
     **/
    std::optional<std::uint32_t> grid(const scene::Handle & field);

    /**
     * Places each instance of a volume through every chain of instances that reaches it from the
     * world, as placeVolume() says. A chain deeper than kernel::geometry::kInstanceDepth is left
     * out, and reported.
     **/
    void placeVolumes();

    /**
     * Places an instance of a volume as kernel code reads it, at the end of a chain of the
     * instances of groups that reach it. The chain names a material and the kinds of ray it is
     * visible to. The innermost instance that names materials gives it, by its slot 0.
     *
     * A volume whose material has a volume program reads its field named density, and each field
     * that program reads, in the order the volume names them. It walks its density, or its first
     * field when it has no density. Any other volume reads its density alone. A volume that would
     * read more than kernel::volume::kMostFields reads the first of them, and one that would read
     * none holds nothing. Each is reported. Its bounds are those of the grids it reads, and one
     * whose grids hold no active voxel is left out.
     **/
    void placeVolume(const Instance & instance, std::vector<std::uint32_t> chain, std::uint32_t material, std::uint32_t visibility);

    /**
     * Bounds a volume by the grids its fields read among grids, skipping those of no active
     * voxel. False when none of them holds one.
     **/
    static bool bound(const std::vector<boost::shared_ptr<const volume::Grid>> & grids, kernel::volume::Volume & placed);

    device::CpuDevice & device_;
    const v3d::colour::Config & config_;
    const scene::Scene & scene_;
    boost::shared_ptr<log::Logger> logger_;
    std::map<std::uint32_t, std::vector<scene::Handle>> groups_;
    std::map<std::uint32_t, std::uint32_t> groupIndex_;
    std::map<std::uint32_t, std::uint32_t> geometryIndex_;
    std::map<std::uint32_t, std::uint32_t> materialIndex_;

    /** The scene's handle of each material among the prototypes', by its index there. **/
    std::vector<scene::Handle> materialHandles_;
    std::map<std::uint32_t, std::set<std::uint32_t>> held_;
    std::set<std::pair<std::uint32_t, std::uint32_t>> deepened_;
    std::set<std::string> reported_;

    /** Each gathered instance's handle, by its index among the instances. **/
    std::vector<scene::Handle> handles_;

    /** Each volume's fields by the scene's index of the volume, or nothing for one left out. **/
    std::map<std::uint32_t, std::optional<std::uint32_t>> volumeIndex_;
    std::vector<Fields> volumeFields_;

    /** Each field's grid among the prototypes', by the scene's index of the field. **/
    std::map<std::uint32_t, std::optional<std::uint32_t>> gridIndex_;

    /**
     * Each instance of a volume by its index among the instances, after the scene's index of the
     * group that holds it, or Group::kWorld.
     **/
    std::vector<std::pair<std::uint32_t, std::uint32_t>> volumeInstances_;

    std::vector<Uncut> uncut_;

    /** What the walk places from and keeps, or none. **/
    Cache * cache_;

    /** The scene's index of every geometry the walk placed. **/
    std::set<std::uint32_t> placed_;

    Prototypes prototypes_;

    /** Every MaterialX material, compiled before the walk, and the primvars they read. **/
    Programs programs_;
};

};  // namespace v3d::moya::geometry::internal
