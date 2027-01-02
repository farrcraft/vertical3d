/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Imported.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

/**
 * The USD reader, which fills the same scene as the glTF reader, and the USD writer, which
 * reads one. This is a library of its own, linked as `v3d::interchange_usd`, and the one that
 * links OpenUSD.
 **/
namespace v3d::interchange::usd {

/**
 * Read a USD stage, .usd, .usda, .usdc or .usdz, as a scene.
 *
 * Every prim that can be placed becomes a node, parents first, and so does a Scope, which
 * groups without placing. A Mesh carries its polygons as the file gives them, a Camera its lens,
 * and a SphereLight or DistantLight its light. A SphereLight shaped to a cone narrower than a
 * half turn is a spot light. Any other prim that cannot be placed is left out with everything
 * beneath it. A Scope that holds materials alone makes no node.
 *
 * A root that places nothing and whose customData marks it vertical3d:generated, as write()
 * marks its own, or Blender:generated is an exporter's own, and is left out: its children are
 * the roots. A mesh, camera, light or curves prim can be part of its parent's node. It must
 * place nothing and be shown, and its parent must be an Xform that carries nothing else. It must
 * also be its parent's only child, as Blender writes an object's data, or be marked
 * vertical3d:holdsParent in its customData, as write() marks one. An instance whose prototype
 * holds one such prim carries it, and every instance of a prototype shares its one mesh. A
 * node's rotation order is its rotate operation's.
 *
 * The timeline is the stage's frames a second and its start and end codes, when the stage
 * gives them.
 *
 * The scene is y up and measured in metres. A stage measured in another unit has every length
 * scaled into metres, as rescale() scales them. A stage that is z up is turned at the top of the
 * hierarchy. A prim at the top whose placement does not move takes the turn into its own
 * placement. One that is keyed is put beneath a group named "stage" that holds the turn, so its
 * keys keep their meaning.
 *
 * A prim whose placement is keyed is read at each time the stage samples it, as linear keys of
 * its translation, its rotation and its scale. A camera's lens and a light's emission are read
 * the same way, as keys of its angle of view or extent and its clipping, and of its colour,
 * intensity and cone. A part that keeps one value is not keyed. The placement, the lens and the
 * emission at rest are those at the stage's start time.
 *
 * A camera whose far plane is infinitely far away has none. displayOpacity is the alpha of
 * displayColor. A primvar of flags, whole numbers, or one to four floats is read among the
 * mesh's others.
 *
 * A light's power is worked out as Blender writes and reads it. A sphere light gives
 * intensity times two to its exposure times pi watts when it is normalized or has no radius,
 * and that times its surface area otherwise. A distant light's intensity is watts per square
 * metre.
 *
 * A mesh's UsdSkel blend shapes are its targets, and the weights of the animation that plays them
 * its node's, keyed at each time the stage samples them. A skeleton of one joint or none that no
 * animation names, which a mesh of blend shapes needs to be played, makes no node. A SkelRoot
 * that holds one mesh, and otherwise only such a skeleton, an animation or materials, carries the
 * mesh. A mesh whose points are keyed is read at rest and at each time the stage samples them,
 * with its normals, and has a note.
 *
 * Each joint of any other skeleton is a node, placed as it rests and with the keys of the
 * skeleton's animation. The skeleton itself is a node above them only when it places something.
 * A mesh bound to it wears a skin, with every influence it has and the method the mesh names. A
 * point with no weight has no influence.
 *
 * Every material is read, bound or not, from its network in the mtlx render context or else the
 * universal one. Its surface is one of MaterialX's definitions, as a .mtlx file the stage refers
 * to gives, or a UsdPreviewSurface, and becomes OpenPBR Surface, translated as moya translates it
 * to render it. A UsdUVTexture with its UVs' transform is a texture, and a UsdPrimvarReader an
 * attribute. The mesh has a slot for each material bound to it and to its face sets of the
 * materialBind family, by the binding for a full render or else for every purpose. An image
 * within a .usdz is one of the scene's, and any other is named where it is.
 *
 * Left out, each with a note: a light of any other kind, a blend shape's shapes in between, and
 * keyed points of a mesh whose faces or count of points change. A skin, a skeleton or an animation
 * whose parts do not match is left out too. A prim that discards its parent's placement is
 * placed beneath its parent anyway, with a note. A material leaves out a surface for another render
 * context, one written in a language of its own such as OSL, and a node that is not one of
 * these. It leaves out what OpenPBR has no counterpart of too, such as an occlusion, and an input
 * in the namespace moya, which moya alone reads.
 *
 * @param path the stage to read
 * @param materialx the directory of MaterialX's standard libraries, which a stage with materials
 *        is read against. Without them each material is read with no surface, with a note
 * @return the scene, or why the stage cannot be opened, with what OpenUSD said of it
 **/
[[nodiscard]] Read read(const std::string& path, const boost::filesystem::path& materialx);

/**
 * Write a scene as a USD stage: a .usda, a .usdc or a .usd, which is written as a .usdc, or a
 * .usdz package. A stage that reads back through read() gives the scene it was written from,
 * within what USD holds.
 *
 * The stage is y up, measured in a unit of metresPerUnit metres, and every length is scaled
 * into it. Its frames a second are the timeline's, a time code is a frame, and the start and end
 * codes are the timeline's first and last frames. A scene with no rate is written at 24 frames
 * a second, over the time its keys span.
 *
 * Every node is a prim beneath one root, named root and marked as made by the writer, which
 * read() leaves out. Blender imports it as an empty that turns and scales the scene to its own
 * axes and metres. A name USD refuses has each character it refuses written as an underscore,
 * and siblings of the same name gain _1, _2 and so on. A node is placed by a translate, the
 * rotate of its order and a scale. A node that is not seen is invisible, and one seen and not
 * rendered is a guide.
 *
 * A node's prim holds its mesh, camera, light or curves itself where it can. A mesh or curves
 * with children of their own, and a mesh more than one node holds, go in a child prim marked
 * as holding its parent's, which read() takes as part of its parent. A shared mesh is written
 * once beneath the abstract prim Prototypes, and each child prim is an instanceable reference
 * to it.
 *
 * A mesh is written as polygons with no subdivision scheme, seen from both sides, keeping its
 * creases. Its normals are the normals attribute, at vertex interpolation where every corner of
 * a point agrees. The first UV set is st and the first colour displayColor, with displayOpacity
 * where any colour is not opaque. The other sets and every other attribute are primvars of their
 * names. An attribute on the corners is indexed, so each different value is stored once.
 *
 * A mesh with targets is written with a UsdSkel blend shape for each. UsdSkel plays those only
 * beneath a SkelRoot, on a mesh bound to a skeleton. The node's prim, or the child that holds its
 * mesh, is therefore a SkelRoot, with a skeleton of one still joint. The node's weights are a
 * SkelAnimation, sampled on every frame when they are keyed. Each instance of a shared mesh is
 * bound to an animation of its own.
 *
 * The joints of a skin are a skeleton, with the nodes between them, and their keys an animation
 * sampled on every frame. Skins that share joints share both, but for a skeleton of its own where
 * one binds a joint at another pose. Every influence is written. The lowest prim that holds a
 * skeleton and its meshes is a SkelRoot. What a joint holds, and what is beneath it and no joint,
 * is beneath a prim that a keyed matrix puts where the joint is. A joint is added for points that
 * follow none. read() takes out what is added. A mesh that wears a skin is written for each node
 * that holds it, and its targets are played by the skeleton's animation. A mesh's keyed points
 * are samples of its points, its normals and its extent at each key's own time.
 *
 * A perspective camera's angle of view is its focal length over a vertical aperture, and an
 * orthographic camera's extent its apertures. A camera with no far plane has one infinitely far
 * away. A point light is a sphere light of no radius treated as a point, whose intensity is four
 * times its watts per steradian, and a spot light adds a shaping cone. A distant light's
 * intensity is its watts per square metre. Curves are a BasisCurves prim of each form they
 * take, and a NurbsCurves prim for open NURBS curves.
 *
 * Every material is written beneath the root's scope mtl, worn or not. Its network of MaterialX's
 * definitions is for the mtlx render context and holds the whole of it. A UsdPreviewSurface for
 * the universal context stands for its surface in tools without MaterialX: its base, metalness,
 * roughness, index, coat, emission, opacity, normal and displacement. A mesh whose faces wear one
 * material is bound to it, and in any other each material is bound to a materialBind subset of the
 * faces that wear it. A slot is read back named after its material. An attribute and a UV set that
 * a material reads are named by their primvars.
 *
 * A node that is a part of a cut-out figure has its numbers as constant primvars in the namespace
 * moya. A material that has a look among the scene's has the look's preview as its
 * UsdPreviewSurface, and the surface of its network is marked for moya when the look is blended.
 *
 * The images are copied into a directory beside the stage, named after it with _textures, or into
 * the .usdz, and every tile of a set of them. The tools make a PNG of one the preview cannot read
 * as it is, or that is of a kind a .usdz does not hold. A PNG holds values from zero to one.
 *
 * Every keyed part is sampled on every frame of the timeline: a placement on its operations,
 * a lens on the camera's attributes and an emission on the light's. A rotation's angles keep
 * close to the frame before, so they turn the short way.
 *
 * A clip is left out with a note, since a stage has one timeline. A constraint is too, and its
 * joints are written as their own keys have them. A cut-out figure is as well, and its joints are
 * written as nodes. Left out also, each with a note: a skin that does not fit its mesh or has a
 * matrix with no inverse, a skin no node wears, and influences no skin uses. A closed NURBS curve
 * other than a uniform cubic B-spline is too, and an attribute whose values do not match its parts.
 * A mesh that has keyed points and targets is written without its targets, with a note. How a
 * target turns normals that differ at a point's corners is left out with a note as well. Keys on a
 * missing camera, light or targets are left out with a note too, and so are keys on a lens the
 * camera does not have, such as the extent of a perspective camera. A node that holds more than one
 * of a mesh, a camera, a light and curves holds the first itself, and the others read back as nodes
 * of their own beneath it, with a note.
 *
 * @param scene the scene to write
 * @param path the file to write, whose extension is .usda, .usdc, .usd or .usdz
 * @param metresPerUnit how many metres the stage's unit is, above zero
 * @param tools what the materials are written with. Without MaterialX's directory only their
 *        previews are written, with a note
 * @return what the scene held that the stage cannot, one line each, or why the stage could not
 *         be written. Its extension may not be one USD writes, or the unit not above zero, or
 *         OpenUSD may not have written the file
 **/
[[nodiscard]] std::expected<std::vector<std::string>, v3d::type::Failure> write(const Scene& scene, const std::string& path, double metresPerUnit = 1.0,
    const MaterialTools& tools = {});

};  // namespace v3d::interchange::usd
