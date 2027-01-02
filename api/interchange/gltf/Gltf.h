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
 * The glTF reader and writer. This is a library of its own, linked as `v3d::interchange_gltf`,
 * because the reader translates materials through MaterialX, which a game that only opens a glTF
 * file does without.
 **/
namespace v3d::interchange::gltf {

/**
 * Read a glTF 2.0 file, .gltf or .glb, as a scene.
 *
 * The scene read is the one the file names as its default, or its first, or every root node
 * when it has none. Each node becomes a node of the scene, parents first, keeping its name, its
 * placement and its mesh, camera and light (KHR_lights_punctual). A mesh that two nodes use is
 * read once, and both nodes name it. A node placed by a matrix is placed by that matrix taken
 * apart into a translation, a rotation and a scale.
 *
 * A mesh's primitives are joined into one mesh of triangles. Strips and fans are cut into
 * triangles, and a primitive with no indices takes its points in order. An attribute whose name
 * starts with an underscore is read among the mesh's others as floats, named without the
 * underscore. Every channel of every animation that moves, turns or scales a node is read, so a
 * file whose animations each move one node plays as one scene. A channel through
 * KHR_animation_pointer that keys a camera's lens or a light's emission is read as a channel of
 * every node that holds that camera or light. A number of a property that no pointer keys keeps
 * its value at rest.
 *
 * Each animation that keys a part of the scene is also a clip of the scene, by its name and with
 * every key it has. The scene's own channels have only the first animation to key each part. In a
 * file the writer made, an animation with no name is the scene's own timeline and no clip, and one
 * with a name is a clip alone.
 *
 * A mesh's morph targets are its targets, named by the targetNames of its extras. A node's weights
 * are its own, or else its mesh's. A channel that keys them, or a pointer to all of a node's
 * weights, is read as keys of the node's weights.
 *
 * A skin that a node wears is one of the scene's, with every set of JOINTS_n and WEIGHTS_n its mesh
 * has. A skin without inverse bind matrices binds each joint by the identity. Every skin is linear.
 *
 * Each rig of the file's V3D_rig is a figure of the scene, read as a game's loader reads it. Its
 * joints are nodes. Its attachments are neither nodes nor meshes, and a material only they wear is
 * not read. The keys of its parts are in its clips and are no channels. Its images are named as a
 * material's are. A rig with a joint outside the scene that is read is left out with a note, and
 * its nodes, its materials and its keys are read as any other is.
 *
 * The constraints that V3D_rig gives a model are the scene's, in the order it lists them, read as a
 * game's loader reads them. Each names joints of the first skin that a mesh wears. The keys that an
 * animation has of them, and its resets of their springs, are those of its clip, or of the scene's
 * own timeline. A slider slides through the clip of its animation. In a file the writer made, the
 * joints it added to the skin for them are taken out of it. Constraints whose skin has a joint
 * outside the scene are left out with a note.
 *
 * Every material is read, and each is OpenPBR Surface, translated as moya translates glTF's own
 * surface to render it. The mesh has a slot for each material its primitives name, and a face is
 * in the slot of its primitive. An image the file holds within itself is one of the scene's, and
 * any other is named where it is. A surface that transmits with no thickness is thin walled.
 *
 * Left out, each with a note: primitives of points or lines, a skin that does not fit its mesh or
 * names a node outside the scene, and a pointer to anything else. A second channel for a part of a
 * node that an earlier channel already keys is left out too. A material leaves out what OpenPBR has
 * no counterpart of, such as an occlusion, and every extension Khronos has not ratified or
 * cgltf does not read.
 *
 * @param path the file to read
 * @param materialx the directory of MaterialX's standard libraries, which a file with materials is
 *        read against. Without them each material is read with no surface, with a note
 * @return the scene, or why the file cannot be read, parsed or validated, or which of its rigs
 *         or its constraints is broken
 **/
[[nodiscard]] Read read(const std::string& path, const boost::filesystem::path& materialx);

/**
 * Write a scene as a glTF 2.0 file: a .glb, or a .gltf with its buffer in a .bin of the same
 * name beside it, as the path's extension says. A file that reads back through read() gives
 * the scene it was written from, within what glTF holds.
 *
 * Every node is written, with its name, its parent, its placement and its mesh, camera and light
 * (KHR_lights_punctual). A node that is not seen is hidden by KHR_node_visibility. The rotation
 * is a quaternion, so a node reads back turning in the order XYZ.
 *
 * A mesh's faces are cut into triangles that keep their winding. Each different set of a point
 * and its corner's values is one glTF point. Normals are always written, and a mesh without them
 * is given each face's own. Each UV set is a TEXCOORD_n, with v turned to run down from the top
 * left. Each colour is a COLOR_n. Each other attribute is written as floats, under its name with
 * an underscore before it.
 *
 * A mesh's targets are morph targets of the points, and of the normals where they turn them, with
 * their names in the targetNames of its extras. Each node that holds the mesh has its own weights,
 * and its keyed ones are a weights channel. A mesh without normals is given targets that turn each
 * face's normal to that of the face they make. Points a target parts are kept apart.
 *
 * A skin is written with the four largest influences of each point, whose weights sum to one, and a
 * note says how many points had more. The writer adds what glTF needs and a scene does not. A node
 * at the top holds a skinned mesh whose own node is placed. A node stands above joints with no
 * ancestor in common. A joint moves the points that follow none. Each is marked in extras, and
 * read() leaves it out.
 *
 * The scene's constraints are those V3D_rig gives a model, with the keys each clip has of them. A
 * game reads them with the first skin, so that skin is given a joint for each node they name and it
 * lacks, and for each node above its joints that is keyed. No point follows such a joint, and it is
 * marked in extras too. A slider slides through the animation of its clip, and through one of its
 * own, with a note, when its clip is none of the scene's. A constraint that read() would refuse is
 * left out with a note, and every one is in a file with no skin.
 *
 * A light's intensity is multiplied by 683 lumens per watt. Each channel is written with its
 * keys and its interpolation. One that keys a camera's lens or a light's emission is written
 * through KHR_animation_pointer, a channel for each property it keys. The scene's own channels and
 * weight keys are one animation with no name, and each clip is one of its name after it.
 *
 * A mesh is one primitive to each of its slots that has a material, and one of the faces that wear
 * none. Those wear a plain white matte material the writer adds, marked in its extras so that
 * read() gives the faces no slot. The colours are a mesh's COLOR_n only when each material it wears
 * reads its first colour as its base colour, since glTF multiplies the two. On any other mesh they
 * are attributes under their own names, with a note.
 *
 * A mesh whose material has a normal map or a stretched highlight is given tangents, which follow
 * its UVs. One with no UVs that a texture reads is given ones of zero, with a note.
 *
 * Every material is written in glTF's core and the ratified KHR_materials_ extensions, as the
 * reverse of how read() translates them. Each is double sided but one with a volume, which glTF
 * asks to be closed. A surface that is not OpenPBR
 * Surface is translated onto it first. An image that is a PNG or a JPEG, with its values in the
 * channels glTF reads, is kept as it is, and any other is made into one through the tools. The
 * images are within a .glb, and for a .gltf in a directory beside it, named after it with
 * _textures.
 *
 * What a material sets and glTF has no place for has a note, such as a pattern on any input, a
 * coat's colour or a displacement. The colour of a subsurface that is not thin walled is written as
 * the base's, with a note.
 *
 * Each cut-out figure is a rig of V3D_rig, with a node for each attachment and an animation for
 * each clip. A tool without the extension shows it at rest and plays its joints. What of it a file
 * cannot hold has a note.
 *
 * Left out, each with a note: creases, curves, a mesh with no face to write, a mesh's keyed
 * points, and keys on a camera, a light or targets the node does not have. A skin that does not fit
 * its node's mesh, or that no node wears, is left out too, and so is a clip with no keys. A node
 * that is seen and not rendered is written as rendered, with a note.
 *
 * @param scene the scene to write
 * @param path the file to write, whose extension is .glb or .gltf
 * @param tools what the materials are written with. MaterialX's directory is read only for a
 *        surface that is not OpenPBR Surface
 * @return what the scene held that glTF cannot, one line each, or why the file could not be
 *         written: its extension is neither .glb nor .gltf, or a file cannot be written
 **/
[[nodiscard]] std::expected<std::vector<std::string>, v3d::type::Failure> write(const Scene& scene, const std::string& path, const MaterialTools& tools = {});

};  // namespace v3d::interchange::gltf
