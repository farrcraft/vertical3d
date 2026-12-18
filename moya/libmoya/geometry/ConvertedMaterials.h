/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/surface/Material.h>

#include <vector>

namespace v3d::moya::colour {
class Inputs;
};  // namespace v3d::moya::colour

namespace v3d::moya::geometry {

struct Prototypes;

/**
 * The prototypes' materials and the values their programs start from, with every colour converted
 * into ACEScg from the space it names, through the inputs: an RI material's colour, and each colour
 * constant of a program. A colour in a space the configuration lacks is read in the working space,
 * and the inputs note why. A layered material's surface holds the parameters its program gives
 * from its converted values, each that is the same at every shading point folded as
 * material::fold() folds it, so what is drawn and what is lit agree. A layered material of no
 * volume terminal holds the media material::enclose() gives that surface. A flattened material holds what
 * material::foldTree() folds past its tree, from its converted values. A hair's material holds the parameters its program gives
 * from its converted values, folded the same way. A material with a volume program holds the
 * medium that program gives from its converted values, folded the same way, so a closed surface
 * encloses the medium a volume of the material reads.
 **/
struct ConvertedMaterials {
    std::vector<kernel::surface::Material> materials;
    std::vector<float> programValues;

    static ConvertedMaterials of(const Prototypes & prototypes, colour::Inputs & inputs);
};

};  // namespace v3d::moya::geometry
