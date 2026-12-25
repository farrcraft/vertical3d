/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/volume/Medium.h>
#include <moya/libmoya/material/Fold.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/texture/Request.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::scene {
class Scene;
};  // namespace v3d::moya::scene

namespace v3d::moya::material {

class Library;

/**
 * A material compiled for shading, and what compiling it left out and why. A layered material's
 * program runs the instructions here from the values here, and names the first of each as zero.
 * The registers of each colour constant are named with the space the colour is in, and every
 * other value is as the program reads it. A volume's medium holds what its program gives where the
 * program's values do not vary. Each group of OSL shaders an Osl instruction runs is held by the
 * number the instruction names it with.
 **/
struct Compiled {
    kernel::surface::Material material;
    kernel::volume::Medium medium;
    std::vector<kernel::program::Instruction> instructions;
    std::vector<float> values;
    std::vector<std::uint32_t> colours;
    std::vector<std::string> spaces;
    std::vector<texture::Request> images;
    std::vector<boost::shared_ptr<const osl::Group>> groups;
    std::vector<std::string> reports;

    /**
     * Whether a displacement's vector is a move in world space, as an OSL displacement moves P,
     * rather than one along the surface's tangent, bitangent and normal.
     **/
    bool displacesInWorld { false };
};

/**
 * Compiles a scene's material whose surface terminal is a node of language `materialx`, `ri` or
 * `osl`.
 *
 * The network is the surface node and every node that feeds it through the scene's connections.
 * Each node becomes the MaterialX node its `shader` names, a node definition such as
 * ND_open_pbr_surface_surfaceshader, with the inputs its primvars give. A node that names no
 * definition the library holds, or is written in another language, is left out, and each input it
 * feeds keeps its own value. Every node that a node graph implements is then flattened into the
 * nodes of the graph, as MaterialX flattens it. Shader, closure and material nodes are not
 * flattened, because their inputs feed moya's BSDF library.
 *
 * A surface of Standard Surface, UsdPreviewSurface or glTF PBR is first translated onto
 * `open_pbr_surface`, as internal::translated() says, before the network is flattened.
 *
 * A surface node of language `ri` is the node of ND_ri_<shader>_surfaceshader, and is translated
 * the same way. The definition is read from `<shader>.mtlx` in the first directory of the options'
 * shaderSearchPath that holds one, before the library's own. RI's `defaultsurface` is RI's
 * `matte`, and a shader neither defines is reported and is `matte` too, with none of its own
 * parameters reported. A node of language `materialx` that names ND_ri_<shader>_surfaceshader
 * reads the same document first, so that it finds the definition an RI node finds.
 *
 * A surface of `open_pbr_surface` makes the material layered, and its program gives OpenPBR's
 * parameters. Each input that is not connected gives the value its node holds, or its
 * definition's default, as a constant. Each input that is connected is compiled from the node
 * that feeds it, and from every node that one reads, each once. A node the program does not
 * compile gives the default of its output, and is reported. An emission input that is connected
 * gives its value only while the program gives it the same at every shading point, because a
 * material's light is made before rendering. Emission that varies is reported, and each node
 * feeding it gives its default. A program that
 * needs more registers than a shading point holds is reported, and each connected input then
 * gives its default. The surface holds the parameters as material::fold() folds the program. The
 * material's program gives its opacity when the opacity varies over the surface. The material
 * transmits when its transmission's weight varies or is more than zero, and subsurfaces when its
 * subsurface's weight does. A material that subsurfaces and whose subsurface colour, radius,
 * radius scale or anisotropy varies is reported, since the medium below it is made before
 * rendering, as enclose() says.
 *
 * A surface of MaterialX's `surface` node whose BSDF is a `chiang_hair_bsdf` makes the material a
 * hair's, and its program gives the hair's parameters, as kernel/program/Hair.h lays them out.
 * Its inputs are compiled as OpenPBR's are, and the hair holds them as material::fold() folds the
 * program. The nodes that give a hair's roughness and absorption are flattened into standard
 * nodes by moya's graphs of them. A surface node's emission, an opacity other than one, and a
 * hair's normal or curve direction are reported, and a hair takes none of them.
 *
 * A surface of MaterialX's `surface` node over any other tree of BSDF nodes makes the material
 * flattened: its program gives the tree in its registers, as internal::BsdfTree flattens it. It
 * takes the surface node's emission, when it is the same at every point, as its light, and its
 * opacity and thin wall. It encloses a medium when a node of its tree transmits, the medium of
 * the VDF its tree lays a dielectric over. An emission that varies is shaded where a path meets
 * it, and a medium that varies where a path crosses into the surface. A program that needs more
 * registers than a shading point holds is reported, and so is a surface node over no BSDF, and
 * the material is then layered with OpenPBR's defaults.
 *
 * A surface of language `osl` makes the material closured: the closures of the group of the
 * surface's shader and the OSL nodes joined to it make its BSDF, as Emitter::closures() compiles
 * it. Its program gathers the group's inputs, which the nodes outside the group feed. A group
 * that is not made is reported, and the material is diffuse. The surface node's `Cs` is the
 * colour of the diffuse closure a device that runs no OSL renders it with. A group that may give a
 * medium closure shades its medium, so the material encloses the medium its closures give where a
 * path crosses into it.
 *
 * A material whose `blend` is not 0 is blended, when its surface is a thin-walled layered or
 * flattened one that may transmit. One whose surface is thin-walled and transmits nothing has
 * nothing to pass, and is as it is without. One of any other surface is reported, and renders as it
 * does without.
 *
 * A material with a volume terminal and no surface terminal is a boundary, which has no BSDF.
 *
 * A surface of any other definition is reported, and the material is layered with OpenPBR's
 * defaults.
 *
 * A colour constant is in the space its primvar names, or the space its document names for it.
 *
 * An image node reads the image images holds at the number its instruction names, its file as the
 * node gives it, the colour space its file input names, and whether its output is a colour. A
 * node with no file reads nothing.
 * A node that reads a primvar names it by its number in primvars, which holds the name of each
 * primvar by its number. A name read first is added at the end. texcoord reads `st`, and
 * geomcolor reads `Cs`.
 **/
/**
 * Sets each of an OpenPBR surface's subsurface colour, radius, radius scale and anisotropy that
 * varies over the surface, as its program folds, to OpenPBR's default. Gives whether any varies.
 **/
bool steadied(const Folded & folded, kernel::surface::OpenPbr & surface);

/**
 * Gives a layered material the media its OpenPBR surface gives, from its surface as its program
 * folds: the medium inside a glass that kernel::volume::openpbr::interior() gives, and the medium below a
 * subsurface that kernel::volume::openpbr::walked() gives. Each subsurface input that varies over the
 * surface takes OpenPBR's default in the second, as steadied() gives it, since both are made
 * before rendering.
 **/
void enclose(const Folded & folded, kernel::surface::Material & material);

/**
 * Gives a flattened material what its program folds to past its tree, as
 * kernel::surface::Material names each part. The parts are the emission it makes its light of,
 * its opacity, the index of its tree's first dielectric, and the medium its tree bounds. An
 * emission that varies sets emissive, an opacity that varies sets programmedOpacity, a medium that
 * varies sets shadedMedium and leaves medium empty, and an index that varies is OpenPBR's default.
 **/
void foldTree(const Folded & folded, kernel::surface::Material & material);

Compiled compile(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars);

/**
 * Compiles a scene's material whose displacement terminal is a node of language `materialx`, `ri`
 * or `osl`, as compile() compiles its surface. The network is the displacement node and every node
 * that feeds it, flattened as compile() flattens a surface's.
 *
 * A displacement node of language `ri` is the node of ND_ri_<shader>_displacementshader, read
 * from `<shader>.mtlx` on the options' shaderSearchPath before the library's own, as an RI
 * surface's definition is. Its graph is flattened into the network, so the displacement it ends
 * in is the terminal. A shader neither defines is reported, and the material does not displace. A
 * node of language `materialx` that names ND_ri_<shader>_displacementshader reads the same
 * document first.
 *
 * A displacement of ND_displacement_float or ND_displacement_vector3 gives a program whose values
 * begin with a displacement's, as kernel/program/Displacement.h lays them out. A float is a
 * displacement along the normal, and a vector3 one along the tangent, the bitangent and the
 * normal, each times the scale. Its inputs are compiled as a surface's are, and a node the
 * program does not compile is reported and gives its default. A displacement of any other
 * definition is reported, and gives a material that does not displace, of no values.
 *
 * A displacement node of language `osl` moves P. The group of it and the OSL nodes joined to it
 * gives how far it moves P, in world space. The program's vector is that move at a scale of one,
 * and the compilation displaces in world space. A group that is not made, or a program that
 * needs more registers than one holds, is reported, and the material does not displace.
 **/
Compiled compileDisplacement(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars);

/**
 * Compiles a scene's material whose volume terminal is a MaterialX `volume` node, as compile()
 * compiles its surface. The volume is rewritten into nodes that feed a medium's values, as
 * internal::rewrittenMedium() says, and gives a program whose values begin with a medium's, as
 * kernel/program/Medium.h lays them out. Its inputs are compiled as a surface's are, and a node
 * the program does not compile is reported and gives its default. The medium holds the program's
 * values as material::fold() folds them. A volume of any other definition is reported, and gives
 * an empty medium of no values.
 **/
Compiled compileVolume(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars);

/** The flattened MaterialX document that compile() reads a material's surface from, as XML. **/
std::string flattened(const Library & library, const scene::Scene & scene, const scene::Handle & material);

};  // namespace v3d::moya::material
