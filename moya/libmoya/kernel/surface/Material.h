/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Hair.h>
#include <moya/libmoya/kernel/surface/MaterialClosure.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/volume/Medium.h>

#include <cstdint>
#include <limits>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::surface {

/** The material of an instance that names none. **/
inline constexpr std::uint32_t kNoMaterial = std::numeric_limits<std::uint32_t>::max();

/** The most closures a material names. **/
inline constexpr std::uint32_t kMostMaterialClosures = 8;

/**
 * A material as shading reads it: the colour its surface node gives, in ACEScg, when it gives
 * one, and the closures its BSDF holds. Each closure's weight is its scale times the surface's
 * colour. A material is one diffuse closure of scale one unless code sets others.
 *
 * A layered material is OpenPBR Surface of its parameters in place of its closures. Its program
 * gives the parameters at a shading point, and a program of no instructions gives the ones
 * surface holds.
 *
 * A hair's material is MaterialX's Chiang hair of its parameters in place of its closures. Its
 * program gives them at a shading point, and a program of no instructions gives the ones hair
 * holds.
 *
 * A closured material's BSDF is the closures a group of OSL shaders gives at a shading point, on a
 * device whose texture access runs groups. On any other its closures make its BSDF.
 *
 * A flattened material's BSDF is the tree of closures its program gives at a shading point, on
 * every device.
 *
 * A layered or flattened material is cut out when its opacity may fall below one: when its
 * program gives the opacity, or the opacity it holds is less than one. A blended material is cut
 * out too. A traversal asks about a hit on a surface only when its material is cut out.
 *
 * A material encloses a medium when a path may cross its surface into it. A layered material
 * does when it is not thin-walled and its transmission's or its subsurface's weight may be more
 * than zero. A flattened one does when it is not thin-walled and a node of its tree transmits or
 * subsurfaces. A closured one does when its group may give a medium or a subsurface closure. Any
 * other does when it names a dielectric closure that is not thin. A boundary is a
 * material with a volume and no surface: it encloses its volume and has no BSDF, so a path passes
 * its surface by.
 * A traversal asks about a boundary's hits as it does a cut-out surface's.
 **/
struct Material {
    glm::vec3 colour { 0.5F };

    /** One when the surface node gives a colour. **/
    std::uint32_t coloured { 0 };

    MaterialClosure closures[kMostMaterialClosures] {};
    std::uint32_t count { 1 };

    /** OpenPBR's parameters, and one when the material is layered by them. **/
    OpenPbr surface;
    std::uint32_t layered { 0 };
    program::Program program;

    /** A hair's parameters, and one when the material is a hair's. **/
    Hair hair;
    std::uint32_t haired { 0 };

    /**
     * One when the material's BSDF is the closures a group of OSL shaders gives, flattened as
     * bsdf/Nodes.h lays them out. The group is of the number closureGroup, and runs after the
     * program, from closureInputCount floats of the registers from closureInputs. Where the
     * group does not run, the material is its closures, as one that is not closured is.
     **/
    std::uint32_t closured { 0 };
    std::uint32_t closureGroup { 0 };
    std::uint32_t closureInputs { 0 };
    std::uint32_t closureInputCount { 0 };

    /**
     * One when the material's BSDF is the tree of closures its program gives, flattened as
     * bsdf/Nodes.h lays it out in the registers from the first.
     *
     * A flattened material's program may give more past its tree, each from a register named
     * here, which is zero for none. treeEmission is the first of three registers of its surface
     * node's emission, and treeOpacity holds its opacity. treeIndex holds the index of the tree's
     * first dielectric. treeMedium is the first register of the medium the tree bounds, laid out
     * as program/Medium.h says. The material holds what each folds to. The emission is surface's
     * emissionColour at an emissionLuminance of one, and the opacity is surface's geometryOpacity
     * when it does not vary. The index is surface's specularIor, and the medium is medium.
     **/
    std::uint32_t flattened { 0 };
    std::uint32_t treeEmission { 0 };
    std::uint32_t treeOpacity { 0 };
    std::uint32_t treeIndex { 0 };
    std::uint32_t treeMedium { 0 };

    /**
     * One when the material's emission is shaded where a path meets it and where a light sample
     * lands on it, rather than folded to the light's colour. A layered material's program gives
     * it, and a flattened one's from treeEmission, when it varies over the surface. A closured
     * material's group gives it as its emission closures. Its light is made only for a group that
     * may emit.
     **/
    std::uint32_t emissive { 0 };

    /**
     * One when the medium the material encloses is read where a path crosses into a surface of it,
     * rather than folded to medium. A flattened material's program gives it from treeMedium when
     * it varies over the surface. A closured material's group gives it as its medium closures, when
     * the group may give one.
     **/
    std::uint32_t shadedMedium { 0 };

    /** One when the program gives the opacity, from a node that feeds it, and it varies. **/
    std::uint32_t programmedOpacity { 0 };

    /** One when the transmission's weight may be more than zero, from its value or a node. **/
    std::uint32_t transmits { 0 };

    /**
     * One when what the material transmits passes as light passes a cut-out, straight on and
     * tinted, rather than as light passes glass. Only a thin-walled layered or flattened material
     * that transmits is blended.
     **/
    std::uint32_t blended { 0 };

    /**
     * One when the material may walk a subsurface. A layered material may when the subsurface's
     * weight may be more than zero, from its value or a node. A flattened one may when its tree
     * holds a subsurface node, and a closured one when its group may give a subsurface closure.
     **/
    std::uint32_t subsurfaces { 0 };

    /** One when the material has a volume and no surface. **/
    std::uint32_t boundary { 0 };

    /**
     * The medium the material encloses: its volume's, when it has a volume, and otherwise the one
     * its OpenPBR transmission gives. A medium of no coefficients lets light through unchanged.
     **/
    volume::Medium medium;

    /**
     * The medium a layered material's subsurface gives, which a path walks once it enters the
     * surface through the subsurface's closure. A flattened or closured material gives the medium
     * where the path enters, so it holds none here.
     **/
    volume::Medium walked;

    /**
     * One when the media the material encloses come from its OpenPBR surface: when it is layered
     * and has no volume terminal.
     **/
    std::uint32_t surfaceMedia { 0 };

    /**
     * The volume's program, whose values begin with a medium's, run where a volume of this
     * material reads its fields. mediumBounded is one when it reads nothing but its fields and
     * constants, so a bound on its fields bounds the medium it gives. A material of no volume has
     * a program of no values.
     **/
    program::Program mediumProgram;
    std::uint32_t mediumBounded { 1 };

    /** Whether a surface of this material may let a ray on through it as no bounce. **/
    MOYA_KERNEL bool cutOut() const {
        return boundary != 0U || blended != 0U || ((layered != 0U || flattened != 0U) && (programmedOpacity != 0U || surface.geometryOpacity < 1.0F));
    }

    /** Whether a path may cross a surface of this material into a medium it encloses. **/
    MOYA_KERNEL bool encloses() const {
        if (boundary != 0U) {
            return true;
        }
        if (layered != 0U) {
            return (transmits != 0U || subsurfaces != 0U) && surface.thinWalled == 0U;
        }
        if (flattened != 0U) {
            return (transmits != 0U || subsurfaces != 0U) && surface.thinWalled == 0U;
        }
        if (closured != 0U && (shadedMedium != 0U || subsurfaces != 0U)) {
            return true;
        }
        for (std::uint32_t i = 0; i < count && i < kMostMaterialClosures; ++i) {
            if (closures[i].model == bsdf::Model::Dielectric && closures[i].thin == 0U) {
                return true;
            }
        }
        return false;
    }
};

};  // namespace v3d::moya::kernel::surface
