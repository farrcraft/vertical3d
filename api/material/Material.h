/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Id.h"
#include "Node.h"
#include "Shader.h"

/**
 * Materials as plain data: OpenPBR Surface's inputs, each fed by a constant, a texture, a mesh's
 * attribute or a pattern node's output, with the table of OpenPBR's inputs. It links no MaterialX,
 * so a game reads a material with this library alone.
 **/
namespace v3d::material {

/**
 * A look for a surface: a name unique in its scene, an id kept for its life, and a shader on each
 * of its terminals that has one. A new material's surface is OpenPBR Surface, with no input set.
 * Its patterns are nodes, each named uniquely in the material, whose outputs feed the shaders'
 * inputs and each other's.
 **/
struct Material {
    std::string name {};
    Id id {};
    std::optional<Shader> surface {};
    std::optional<Shader> displacement {};
    std::optional<Shader> volume {};
    std::map<std::string, Node> nodes {};

    /** A new material of a name, with a new id and OpenPBR Surface as its surface. **/
    static Material make(std::string name);

    bool operator==(const Material&) const = default;
};

/**
 * What is wrong with a material, as a sentence for each fault, or nothing when it is sound.
 *
 * On OpenPBR Surface, an input it does not have, a constant of another type than the input's or
 * outside the input's range, and anything but a constant on a uniform input are each reported.
 * On any shader or node, three faults are reported: a constant whose value is not of its type, an
 * output of a node the material lacks, and a node that reads its own output. A constant, a
 * texture or a position with a number that is not finite is reported too. Whether a node's
 * definition exists and takes its inputs is MaterialX's to say, which the MaterialX library checks.
 **/
std::vector<std::string> check(const Material& material);

};  // namespace v3d::material
