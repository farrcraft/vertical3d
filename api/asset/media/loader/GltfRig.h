/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Loader.h>
#include <api/log/Logger.h>

#include <string_view>

#include <boost/shared_ptr.hpp>

namespace v3d::asset::media::loader {
/**
 * Reads the cut-out rigs of a glTF 2.0 file, in either the .gltf or the .glb packaging, into
 * v3d::animation::rig::Rigs and their clips, as the V3D_rig extension holds them.
 *
 * It reads the same files as Gltf, which reads a file as a model. A caller asks for a rig by
 * loading the file as a kind::Rig. A file without V3D_rig holds no rig and is refused.
 *
 * Each rig's joints are its listed nodes, placed in the space of the node that holds its roots.
 * Its attachments are the nodes its skins list, each read as its type says. Every point is
 * taken into the rig's space at the setup pose: a skinned mesh's as glTF skins it, and any
 * other through its slot's joint as the rig sets it up, shear included. A region's image is the
 * rectangle its quad's uvs span. A mesh's is the rectangle its extension gives, or else the one its
 * uvs span, so a linked mesh shows its own.
 *
 * Each animation that keys a rig becomes a clip of it. A joint's rotation keys are quaternions
 * about z, and become angles that run on from key to key, each turned the short way from the
 * one before. Keyed visibility becomes the attachment a slot shows: the one a key makes visible,
 * or none once the one shown is hidden. The slots' order keys become one key of the whole draw
 * order at each of their times. A rig's events and the keys of them are read from V3D_rig, and
 * a clip lasts until its last key, an event's included. Its constraints are read from there too,
 * with the keys and resets of them, and a slider holds the clip of the animation it names.
 *
 * A file whose indices do not hold is refused with the reason. That is a joint whose parent
 * comes after it, or a slot, skin, attachment or key that names what the file or the rig lacks.
 * It is also a mesh whose uvs, triangles, weights or targets do not match its points, and a
 * linked mesh whose source is not a mesh. An event with no name or another's is refused too, and
 * so is an event key that names no event or comes before the one listed before it. A constraint
 * that lacks what it needs, or poses the joint it follows, is refused as well. Keys of a node no
 * rig holds are left out, and noted.
 **/
class GltfRig final : public Loader {
 public:
    /**
     **/
    GltfRig(const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * @param name the path to a .gltf or .glb file
     * @return the rigs, or why not: the file cannot be read, parsed or validated, holds no
     *         V3D_rig, or holds a rig that does not hold together
     **/
    [[nodiscard]] Loaded load(std::string_view name) override;
};
};  // namespace v3d::asset::media::loader
