/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Declaration.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <string>
#include <vector>

namespace v3d::moya::hydra::prim {

/**
 * A material prim's network, as the scene index's material schema gives it, in the terms of
 * moya's `shader`, `connection` and `material` objects.
 *
 * **The network is MaterialX's render context, `mtlx`, or else the universal one**, which holds
 * UsdPreviewSurface's nodes. A node of MaterialX names its definition, such as
 * `ND_open_pbr_surface_surfaceshader`, which it keeps. UsdPreviewSurface, UsdUVTexture,
 * UsdTransform2d and each UsdPrimvarReader take MaterialX's definitions of them, whose outputs
 * named `result` and `surface` are `out`.
 *
 * **A node written in OSL names its file**, as UsdShade names a shader by its source. Its
 * `info:implementationSource` is `sourceAsset`, and it has an `info:osl:sourceAsset`, the source
 * type `osl` in any case, or an `info:sourceAsset` whose file ends in `.osl` or `.oso`. The node
 * is of language `osl`, and its shader is the asset as an input's asset is. Its outputs keep
 * their names. A node whose OSL is given as `sourceCode` is noted and left out, since moya
 * compiles a shader only from its file. Any other node is of language `materialx`.
 *
 * **A node is named by the material's path and its own.** A node of the material's subtree,
 * which the network names by its path from the material, is named by its whole path, as
 * `/Looks/wood/Surface`. A node outside it, such as one of a node graph two materials share, is
 * named by the material's path, a colon and its own path, as `/Looks/wood:/Looks/Shared/Noise`,
 * since a prim's path holds no colon. A connection is named by the node it feeds, a dot and the
 * input, as `/Looks/wood/Surface.base_color`.
 *
 * **Each parameter of a node is one of its inputs**, of a type moya's scene holds. A vector of
 * three takes its type from the parameter's role, and a colour keeps the colour space it names.
 * An asset is its resolved path, its directories separated by slashes, or the path as written
 * when it resolves to none. A parameter of a type the scene does not hold is noted and left out.
 * One with no value is left out unnoted.
 *
 * **A texture's file names its image's colour space.** UsdUVTexture's `sourceColorSpace`, which
 * the scene index gives as its file's colour space, is `srgb_texture` for `sRGB` and `Raw` for
 * `raw`, and names none for `auto`. Its wraps `repeat` and `useMetadata` are `periodic`.
 *
 * **A primvar a node reads takes the name moya's scene gives it**, as `Primvar::nameOf()` gives
 * it: the `varname` of a UsdPrimvarReader and the `geomprop` of MaterialX's `geompropvalue`.
 *
 * **A surface node's parameter `moya:blend` is the material's `blend`**, for any number but 0, and
 * is no input of the node.
 *
 * **A UsdPreviewSurface's displacement terminal** is a node of `ND_displacement_float` of its own,
 * named by the surface's node and `.displacement`, which takes the surface's `displacement`.
 **/
struct Material {
    /**
     * One node of the network: the object's name, the shader it runs and its language, and its
     * inputs. The shader is a MaterialX definition, or an OSL shader's file.
     **/
    struct Node {
        std::string name;
        std::string shader;
        std::string language;
        /** Each input as the scene declares it: constant, with its value as its fallback. **/
        std::vector<scene::Declaration> inputs;
    };

    /**
     * What a node runs, as its network names it: the identifier of its definition, or the file of
     * its OSL shader, and its language.
     **/
    struct Source {
        std::string identifier;
        std::string language;
    };

    /** One node's output feeding another node's input, the nodes named by their objects. **/
    struct Connection {
        std::string name;
        std::string from;
        std::string output;
        std::string to;
        std::string input;
    };

    /** The node and output that give one of the material's terminals. **/
    struct Terminal {
        std::string node;
        std::string output;
    };

    std::vector<Node> nodes;
    std::vector<Connection> connections;
    /** Its terminals by moya's names: `surface`, `displacement` and `volume`. **/
    std::map<std::string, Terminal> terminals;
    /** Whether its surface asks to be blended, as the scene's material parameter `blend` does. **/
    bool blend { false };
    /** What was noted of the prim, as phrases about it. **/
    std::vector<std::string> notes;

    /**
     * The material a material prim's data source gives, by the prim's path. A colour parameter
     * that names no colour space takes the space given, unless it is empty.
     **/
    static Material read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim, const std::string & unnamed = {});
};

};  // namespace v3d::moya::hydra::prim
