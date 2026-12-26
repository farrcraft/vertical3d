/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Gltf.h"

#include <api/asset/Loader.h>
#include <api/asset/media/kind/Model.h>
#include <api/image/Image.h>
#include <api/interchange/GltfFile.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Event.h>
#include <api/asset/media/internal/Attributes.h>
#include <api/asset/media/internal/Bucket.h>
#include <api/asset/media/internal/Dropped.h>
#include <api/asset/media/internal/Embedded.h>
#include <api/interchange/rig/Events.h>
#include <api/interchange/rig/Extension.h>
#include <api/asset/media/internal/Placed.h>
#include <api/asset/media/internal/Rig.h>
#include <api/asset/media/internal/Span.h>
#include <api/interchange/rig/constraint/Keying.h>
#include <api/interchange/rig/constraint/SkeletonConstraints.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones. Its implementation half is compiled once, in v3dlib_interchange.
#include <cgltf.h>  // NOLINT(build/include_order)

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::asset::media::loader {

namespace {

// what V3D_rig holds, a model's events and constraints among it
namespace extended = v3d::interchange::rig;

// the scheme that starts a data uri
constexpr std::string_view DATA_SCHEME = "data:";

internal::Attributes attributesOf(const cgltf_primitive& primitive) {
    internal::Attributes found;
    for (cgltf_size index = 0; index < primitive.attributes_count; ++index) {
        const cgltf_attribute& attribute = primitive.attributes[index];
        switch (attribute.type) {
            case cgltf_attribute_type_position:
                found.position = attribute.data;
                break;
            case cgltf_attribute_type_normal:
                found.normal = attribute.data;
                break;
            case cgltf_attribute_type_texcoord:
                // the first set only. A second set is a lightmap or a detail layer, and the
                // vertex layout has room for one set
                if (attribute.index == 0) {
                    found.uv = attribute.data;
                }
                break;
            case cgltf_attribute_type_joints:
                if (attribute.index == 0) {
                    found.joints = attribute.data;
                } else {
                    found.moreInfluences = true;
                }
                break;
            case cgltf_attribute_type_weights:
                if (attribute.index == 0) {
                    found.weights = attribute.data;
                }
                break;
            default:
                break;
        }
    }
    return found;
}

/**
 * The nodes the traversal starts from: the scene the file names, or its first, or every root
 * when it has none.
 **/
std::vector<const cgltf_node*> roots(const cgltf_data& data) {
    std::vector<const cgltf_node*> found;
    const cgltf_scene* scene = data.scene;
    if (scene == nullptr && data.scenes_count > 0) {
        scene = &data.scenes[0];
    }
    if (scene != nullptr) {
        for (cgltf_size index = 0; index < scene->nodes_count; ++index) {
            found.push_back(scene->nodes[index]);
        }
        return found;
    }
    for (cgltf_size index = 0; index < data.nodes_count; ++index) {
        if (data.nodes[index].parent == nullptr) {
            found.push_back(&data.nodes[index]);
        }
    }
    return found;
}

/**
 * The skin of the first skinned mesh a traversal from this node reaches, or null.
 **/
const cgltf_skin* firstSkin(const cgltf_node& node) {
    if (node.mesh != nullptr && node.skin != nullptr) {
        return node.skin;
    }
    for (cgltf_size index = 0; index < node.children_count; ++index) {
        const cgltf_skin* skin = firstSkin(*node.children[index]);
        if (skin != nullptr) {
            return skin;
        }
    }
    return nullptr;
}

glm::mat4 worldOf(const cgltf_node& node) {
    glm::mat4 world(1.0F);
    cgltf_node_transform_world(&node, glm::value_ptr(world));
    return world;
}

/**
 * A joint's rest pose, local to its parent. The specification requires a node that a clip
 * animates to give its transform as a translation, a rotation and a scale. A node given as a
 * matrix is decomposed, which is exact for any matrix without shear.
 **/
void restOf(const cgltf_node& node, v3d::animation::Skeleton::Joint* joint) {
    if (node.has_matrix != 0) {
        const glm::mat4 local = glm::make_mat4(node.matrix);
        joint->translation = glm::vec3(local[3]);
        joint->scale = glm::vec3(glm::length(glm::vec3(local[0])), glm::length(glm::vec3(local[1])), glm::length(glm::vec3(local[2])));
        const glm::mat3 turn(glm::vec3(local[0]) / joint->scale.x, glm::vec3(local[1]) / joint->scale.y,
            glm::vec3(local[2]) / joint->scale.z);
        joint->rotation = glm::quat_cast(turn);
        return;
    }
    if (node.has_translation != 0) {
        joint->translation = glm::make_vec3(node.translation);
    }
    if (node.has_rotation != 0) {
        // glTF stores x, y, z, w and glm's constructor takes w first
        joint->rotation = glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]);
    }
    if (node.has_scale != 0) {
        joint->scale = glm::make_vec3(node.scale);
    }
}

/**
 * The skin's parent of each of its joints: the nearest ancestor that is also one of its
 * joints, by its index in the skin, or -1.
 **/
std::vector<int32_t> skinParents(const cgltf_skin& skin) {
    std::map<const cgltf_node*, int32_t> index;
    for (cgltf_size joint = 0; joint < skin.joints_count; ++joint) {
        index[skin.joints[joint]] = static_cast<int32_t>(joint);
    }
    std::vector<int32_t> parents(skin.joints_count, -1);
    for (cgltf_size joint = 0; joint < skin.joints_count; ++joint) {
        for (const cgltf_node* above = skin.joints[joint]->parent; above != nullptr; above = above->parent) {
            const std::map<const cgltf_node*, int32_t>::const_iterator found = index.find(above);
            if (found != index.end()) {
                parents[joint] = found->second;
                break;
            }
        }
    }
    return parents;
}

/**
 * Read a skin into a skeleton whose parents precede their children, keeping the skin's own
 * order wherever it already does, and record how the rest of the traversal reaches its joints.
 **/
v3d::animation::Skeleton readSkeleton(const cgltf_skin& skin, internal::Rig* rig) {
    const std::vector<int32_t> parents = skinParents(skin);
    rig->skin = &skin;
    rig->order.assign(skin.joints_count, 0);

    // repeatedly take every joint whose parent is already placed. Each sweep over a tree
    // places at least one joint, so the loop ends
    std::vector<bool> placed(skin.joints_count, false);
    std::vector<cgltf_size> sequence;
    while (sequence.size() < skin.joints_count) {
        for (cgltf_size joint = 0; joint < skin.joints_count; ++joint) {
            if (!placed[joint] && (parents[joint] < 0 || placed[static_cast<std::size_t>(parents[joint])])) {
                rig->order[joint] = static_cast<std::uint16_t>(sequence.size());
                placed[joint] = true;
                sequence.push_back(joint);
            }
        }
    }

    v3d::animation::Skeleton skeleton;
    for (const cgltf_size joint : sequence) {
        const cgltf_node& node = *skin.joints[joint];
        v3d::animation::Skeleton::Joint read;
        read.name = node.name != nullptr ? node.name : std::string();
        read.parent = parents[joint] < 0 ? -1 : rig->order[static_cast<std::size_t>(parents[joint])];
        restOf(node, &read);
        if (skin.inverse_bind_matrices != nullptr) {
            cgltf_accessor_read_float(skin.inverse_bind_matrices, joint, glm::value_ptr(read.inverseBind), 16);
        }
        rig->joints[&node] = static_cast<std::uint16_t>(skeleton.joints.size());
        rig->bound.push_back(worldOf(node) * read.inverseBind);
        skeleton.joints.push_back(read);
    }

    // the world matrix of the first joint's parent, typically an armature's scale, becomes
    // the skeleton's root
    const cgltf_node* above = skin.joints[sequence.front()]->parent;
    if (above != nullptr) {
        skeleton.root = worldOf(*above);
    }
    return skeleton;
}

/**
 * Whether a skin's inverse bind matrices can be read for every one of its joints. They are read
 * by joint index, and cgltf checks neither that index against the accessor's count nor the
 * accessor's type. A skin without inverse bind matrices binds every joint by the identity.
 **/
bool bindsEveryJoint(const cgltf_skin& skin) {
    const cgltf_accessor* matrices = skin.inverse_bind_matrices;
    return matrices == nullptr || (matrices->type == cgltf_type_mat4 && matrices->count >= skin.joints_count);
}

/**
 * The joint an unskinned mesh in a skinned model follows: its own node or nearest ancestor that
 * is a joint, or the first root when it is under none.
 **/
std::uint16_t followed(const cgltf_node& node, const internal::Rig& rig) {
    for (const cgltf_node* at = &node; at != nullptr; at = at->parent) {
        const std::map<const cgltf_node*, std::uint16_t>::const_iterator found = rig.joints.find(at);
        if (found != rig.joints.end()) {
            return found->second;
        }
    }
    return 0;
}

/**
 * Where a node's primitives are placed. Without a skeleton, that is the node's world matrix.
 * The specification requires a mesh bound to the kept skin to be placed by its joints alone,
 * so its own node is ignored. Any other mesh follows a joint. It is taken into the space that
 * joint's skinning matrix expects, so it stands where the file put it while the joint is at
 * rest.
 **/
internal::Placed placement(const cgltf_node& node, const internal::Rig& rig, internal::Dropped* dropped) {
    internal::Placed placed;
    if (rig.skin == nullptr) {
        placed.world = worldOf(node);
        return placed;
    }
    if (node.skin == rig.skin) {
        placed.skinned = true;
        return placed;
    }
    if (node.skin != nullptr) {
        dropped->skins = true;
    }
    placed.joint = followed(node, rig);
    placed.world = glm::inverse(rig.bound[placed.joint]) * worldOf(node);
    return placed;
}

/**
 * Put every primitive of a node's mesh, and of its children's meshes, into the bucket of its
 * material. A bucket is opened the first time its material is reached. Meshes are reached
 * through the node hierarchy, not the file's mesh list, so each is placed by its node.
 **/
void collect(const cgltf_node& node, const internal::Rig& rig, std::vector<internal::Bucket>* buckets, internal::Dropped* dropped) {
    if (node.mesh != nullptr) {
        const internal::Placed where = placement(node, rig, dropped);

        for (cgltf_size index = 0; index < node.mesh->primitives_count; ++index) {
            const cgltf_primitive& primitive = node.mesh->primitives[index];
            const internal::Attributes attributes = attributesOf(primitive);
            if (attributes.position == nullptr) {
                continue;
            }
            // a strip and a fan become a list as they are appended. Points and lines are
            // dropped
            if (primitive.type != cgltf_primitive_type_triangles && primitive.type != cgltf_primitive_type_triangle_strip &&
                primitive.type != cgltf_primitive_type_triangle_fan) {
                dropped->lines = true;
                continue;
            }
            std::vector<internal::Bucket>::iterator bucket = buckets->begin();
            while (bucket != buckets->end() && bucket->material != primitive.material) {
                ++bucket;
            }
            if (bucket == buckets->end()) {
                buckets->push_back(internal::Bucket{ primitive.material, {} });
                bucket = buckets->end() - 1;
            }
            internal::Placed placed = where;
            placed.primitive = &primitive;
            placed.attributes = attributes;
            bucket->primitives.push_back(placed);
        }
    }
    for (cgltf_size index = 0; index < node.children_count; ++index) {
        collect(*node.children[index], rig, buckets, dropped);
    }
}

/**
 * A note for each kind of data the traversal found that the model cannot hold.
 **/
std::vector<std::string> notesOf(const internal::Dropped& dropped) {
    std::vector<std::string> notes;
    if (dropped.skins) {
        notes.emplace_back("meshes are bound to more than one skin. The first is kept, and a mesh bound to another "
            "follows a joint of it rigidly");
    }
    if (dropped.influences) {
        notes.emplace_back("some vertices have more than four influences, and only the first four are kept");
    }
    if (dropped.channels) {
        notes.emplace_back("nodes that are not joints of the skeleton are animated, and no clip keeps them");
    }
    if (dropped.unweighted) {
        notes.emplace_back("some skinned vertices have no weight, and follow the skeleton's first root");
    }
    if (dropped.lines) {
        notes.emplace_back("primitives of points or lines are left out of a model of triangles");
    }
    if (dropped.joints) {
        notes.emplace_back("some vertices are weighted to joints outside their skin, and those weights are left out");
    }
    if (dropped.events) {
        notes.emplace_back("event keys are left out, since a model without a skeleton has no clips");
    }
    return notes;
}

/**
 * A skinned vertex's influence, in the skeleton's joint order and with weights that sum to
 * one. A weight given to a joint the skin does not have is left out. A vertex whose weights
 * then sum to zero or less follows the first root.
 **/
v3d::model::Model::Influence influenceOf(const internal::Attributes& attributes, cgltf_size index, const internal::Rig& rig, internal::Dropped* dropped) {
    v3d::model::Model::Influence influence;
    influence.weights = glm::vec4(1.0F, 0.0F, 0.0F, 0.0F);
    if (attributes.joints == nullptr || attributes.weights == nullptr) {
        dropped->unweighted = true;
        return influence;
    }
    cgltf_uint joints[4] = {0, 0, 0, 0};
    glm::vec4 weights(0.0F);
    cgltf_accessor_read_uint(attributes.joints, index, joints, 4);
    // an integer weight reads as its normalised value
    cgltf_accessor_read_float(attributes.weights, index, glm::value_ptr(weights), 4);
    for (int slot = 0; slot < 4; ++slot) {
        if (joints[slot] < rig.order.size()) {
            influence.joints[slot] = rig.order[joints[slot]];
        } else if (weights[slot] != 0.0F) {
            weights[slot] = 0.0F;
            dropped->joints = true;
        }
    }
    const float sum = weights.x + weights.y + weights.z + weights.w;
    if (sum <= 0.0F) {
        dropped->unweighted = true;
        influence.joints = glm::u16vec4(0);
        return influence;
    }
    influence.weights = weights / sum;
    return influence;
}

/**
 * Append a primitive's triangles to the merged index list. They are appended as a list,
 * whatever mode the primitive was drawn in.
 *
 * A primitive's indices address its own vertices, so each is offset by the primitive's base
 * vertex in the merged array. A primitive with no indices gets a sequential run, because the
 * merged model is drawn indexed.
 *
 * A strip or a fan becomes a list wound as glTF winds them. Every other triangle of a strip
 * swaps its first two corners, so that all of them face the same way. Every triangle of a fan
 * shares the fan's first vertex.
 **/
void appendIndices(const cgltf_primitive& primitive, const internal::Span& span, std::vector<std::uint32_t>* indices) {
    const std::size_t baseVertex = span.baseVertex;
    const cgltf_size count = span.count;
    std::vector<std::uint32_t> order;
    if (primitive.indices != nullptr) {
        order.resize(primitive.indices->count);
        for (cgltf_size index = 0; index < order.size(); ++index) {
            order[index] = static_cast<std::uint32_t>(cgltf_accessor_read_index(primitive.indices, index) + baseVertex);
        }
    } else {
        order.resize(count);
        std::iota(order.begin(), order.end(), static_cast<std::uint32_t>(baseVertex));
    }

    if (primitive.type == cgltf_primitive_type_triangles) {
        indices->insert(indices->end(), order.begin(), order.end());
        return;
    }
    const bool strip = primitive.type == cgltf_primitive_type_triangle_strip;
    for (std::size_t first = 0; first + 2 < order.size(); ++first) {
        const bool swapped = strip && (first % 2) == 1;
        if (strip) {
            indices->push_back(order[swapped ? first + 1 : first]);
            indices->push_back(order[swapped ? first : first + 1]);
            indices->push_back(order[first + 2]);
        } else {
            indices->push_back(order[first + 1]);
            indices->push_back(order[first + 2]);
            indices->push_back(order[0]);
        }
    }
}

/**
 * Append one primitive's vertices to the merged array, placed by its node and with its
 * indices rebased onto the array.
 **/
void appendPrimitive(const internal::Placed& placed, const internal::Rig& rig, v3d::model::Model* model, internal::Dropped* dropped) {
    const cgltf_primitive& primitive = *placed.primitive;
    const internal::Attributes& attributes = placed.attributes;
    // a normal is turned by the inverse transpose, so it stays perpendicular to its surface
    // under an uneven scale. It is then renormalised, because a scale changes its length
    const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(placed.world)));

    const std::size_t baseVertex = model->vertices().size();
    const cgltf_size count = attributes.position->count;
    model->vertices().resize(baseVertex + count);

    for (cgltf_size index = 0; index < count; ++index) {
        v3d::model::Model::Vertex& vertex = model->vertices()[baseVertex + index];
        cgltf_accessor_read_float(attributes.position, index, &vertex.position.x, 3);
        vertex.position = glm::vec3(placed.world * glm::vec4(vertex.position, 1.0F));
        if (attributes.normal != nullptr) {
            cgltf_accessor_read_float(attributes.normal, index, &vertex.normal.x, 3);
            const glm::vec3 turned = normals * vertex.normal;
            const float length = glm::length(turned);
            vertex.normal = length > 0.0F ? turned / length : turned;
        }
        if (attributes.uv != nullptr) {
            cgltf_accessor_read_float(attributes.uv, index, &vertex.uv.x, 2);
        }
    }

    if (rig.skin != nullptr) {
        dropped->influences = dropped->influences || attributes.moreInfluences;
        for (cgltf_size index = 0; index < count; ++index) {
            v3d::model::Model::Influence influence;
            influence.joints[0] = placed.joint;
            influence.weights = glm::vec4(1.0F, 0.0F, 0.0F, 0.0F);
            model->influences().push_back(placed.skinned ? influenceOf(attributes, index, rig, dropped) : influence);
        }
    }

    appendIndices(primitive, {.baseVertex = baseVertex, .count = count}, &model->indices());
}

/**
 * Read one channel of a clip. Returns false when the channel animates a node that is not a
 * joint, or a path other than translation, rotation and scale. Morph target weights are
 * dropped without a report, because a model has no morph targets.
 **/
bool readChannel(const cgltf_animation_channel& source, const internal::Rig& rig, v3d::animation::Channel* channel,
    internal::Dropped* dropped) {
    using v3d::animation::Channel;
    if (source.sampler == nullptr || source.target_node == nullptr) {
        return false;
    }
    switch (source.target_path) {
        case cgltf_animation_path_type_translation:
            channel->path = Channel::Path::Translation;
            break;
        case cgltf_animation_path_type_rotation:
            channel->path = Channel::Path::Rotation;
            break;
        case cgltf_animation_path_type_scale:
            channel->path = Channel::Path::Scale;
            break;
        default:
            return false;
    }
    const std::map<const cgltf_node*, std::uint16_t>::const_iterator joint = rig.joints.find(source.target_node);
    if (joint == rig.joints.end()) {
        dropped->channels = true;
        return false;
    }
    channel->joint = joint->second;

    const cgltf_animation_sampler& sampler = *source.sampler;
    switch (sampler.interpolation) {
        case cgltf_interpolation_type_step:
            channel->interpolation = Channel::Interpolation::Step;
            break;
        case cgltf_interpolation_type_cubic_spline:
            channel->interpolation = Channel::Interpolation::CubicSpline;
            break;
        default:
            channel->interpolation = Channel::Interpolation::Linear;
            break;
    }

    channel->times.resize(sampler.input->count);
    for (cgltf_size key = 0; key < sampler.input->count; ++key) {
        cgltf_accessor_read_float(sampler.input, key, &channel->times[key], 1);
    }
    // a translation or a scale is three floats, and a rotation is four. An integer rotation
    // reads as its normalised value
    const cgltf_size width = channel->path == Channel::Path::Rotation ? 4 : 3;
    channel->values.assign(sampler.output->count, glm::vec4(0.0F));
    for (cgltf_size value = 0; value < sampler.output->count; ++value) {
        cgltf_accessor_read_float(sampler.output, value, glm::value_ptr(channel->values[value]), width);
    }
    return true;
}

/**
 * Every animation in the file as a clip of the skeleton's joints, named as the file named it.
 **/
std::vector<v3d::animation::Clip> readClips(const cgltf_data& data, const internal::Rig& rig, internal::Dropped* dropped) {
    std::vector<v3d::animation::Clip> clips;
    for (cgltf_size index = 0; index < data.animations_count; ++index) {
        const cgltf_animation& animation = data.animations[index];
        v3d::animation::Clip clip;
        clip.name = animation.name != nullptr ? animation.name : std::string();
        for (cgltf_size channel = 0; channel < animation.channels_count; ++channel) {
            v3d::animation::Channel read;
            if (!readChannel(animation.channels[channel], rig, &read, dropped)) {
                continue;
            }
            if (!read.times.empty()) {
                clip.duration = std::max(clip.duration, read.times.back());
            }
            clip.channels.push_back(read);
        }
        clips.push_back(clip);
    }
    return clips;
}

/**
 * The keys one animation gives a model's constraints, and its resets of their springs.
 *
 * @param clip given the keys, and as long as the last of them
 * @return nothing, or why not: a key is of what the model does not hold, or is broken
 **/
std::expected<void, v3d::type::Failure> readConstraintKeys(const cgltf_animation& animation, const extended::constraint::Keying& keying, v3d::animation::Clip* clip) {
    // a pointer to a model's constraint is /extensions/V3D_rig/constraints/{}/{}
    constexpr std::size_t PARTS = 5;
    for (cgltf_size index = 0; index < animation.channels_count; ++index) {
        const cgltf_animation_channel& channel = animation.channels[index];
        const std::expected<std::optional<std::string>, v3d::type::Failure> pointer = extended::pointerOf(channel);
        if (!pointer) {
            return std::unexpected(pointer.error());
        }
        const std::vector<std::string> parts = extended::pointerParts(pointer->value_or(std::string()));
        if (channel.sampler == nullptr || parts.size() < 3 || parts[0] != "extensions" || parts[1] != "V3D_rig" || parts[2] != "constraints") {
            continue;
        }
        if (parts.size() != PARTS) {
            return v3d::type::fail("the keys of " + **pointer + " key nothing V3D_rig holds");
        }
        const std::expected<float, v3d::type::Failure> last = keying.read(*channel.sampler, **pointer, &clip->constraints);
        if (!last) {
            return std::unexpected(last.error());
        }
        clip->duration = std::max(clip->duration, *last);
    }
    std::expected<extended::constraint::Keying::Resets, v3d::type::Failure> resets = extended::constraint::Keying::resets(animation);
    if (!resets) {
        return std::unexpected(resets.error());
    }
    if (const std::expected<void, v3d::type::Failure> valid = keying.check(resets->model); !valid) {
        return valid;
    }
    if (!resets->model.empty()) {
        clip->duration = std::max(clip->duration, resets->model.back().time);
        clip->constraints.resets = std::move(resets->model);
    }
    return {};
}

/**
 * The events V3D_rig defines for a model, and the keys each animation gives them.
 *
 * @param model given the events, and its clips the keys. It has a clip for each animation, or
 *        none when it has no skeleton
 * @return nothing, or why not: an event or a key is not one the model can hold
 **/
std::expected<void, v3d::type::Failure> readEvents(const cgltf_data& data, v3d::model::Model* model, internal::Dropped* dropped) {
    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> extension = extended::extension(data.data_extensions, data.data_extensions_count, "V3D_rig");
    if (!extension) {
        return std::unexpected(extension.error());
    }
    if (*extension) {
        std::expected<std::vector<v3d::animation::Event>, v3d::type::Failure> events = extended::readEvents(**extension);
        if (!events) {
            return std::unexpected(events.error());
        }
        model->events() = std::move(*events);
    }
    for (cgltf_size index = 0; index < data.animations_count; ++index) {
        const cgltf_animation& animation = data.animations[index];
        const std::string what = "the animation '" + std::string(animation.name != nullptr ? animation.name : "") + "': ";
        std::expected<extended::EventKeys, v3d::type::Failure> keys = extended::readEventKeys(animation);
        if (!keys) {
            return v3d::type::fail(what + keys.error().reason);
        }
        if (const std::expected<void, v3d::type::Failure> valid = v3d::animation::Event::validate(keys->model, model->events()); !valid) {
            return v3d::type::fail(what + valid.error().reason);
        }
        if (keys->model.empty()) {
            continue;
        }
        if (model->clips().empty()) {
            dropped->events = true;
            continue;
        }
        v3d::animation::Clip& clip = model->clips()[index];
        clip.duration = std::max(clip.duration, keys->model.back().time);
        clip.events = std::move(keys->model);
    }
    return {};
}

/**
 * The constraints V3D_rig gives a model's skeleton, and the keys each animation gives them.
 *
 * @param rig the skeleton's joints
 * @param model given the constraints, and its clips the keys. It has a clip for each animation, or
 *        none when it has no skeleton
 * @return nothing, or why not: a constraint or a key is broken
 **/
std::expected<void, v3d::type::Failure> readConstraints(const cgltf_data& data, const internal::Rig& rig, v3d::model::Model* model) {
    using extended::constraint::Keying;
    using extended::constraint::SkeletonConstraints;
    const std::expected<std::optional<boost::json::object>, v3d::type::Failure> extension = extended::extension(data.data_extensions, data.data_extensions_count, "V3D_rig");
    if (!extension) {
        return std::unexpected(extension.error());
    }
    const boost::json::object holder = extension->value_or(boost::json::object());
    const std::expected<SkeletonConstraints::Found, v3d::type::Failure> found = SkeletonConstraints::read(data, holder, rig.joints, &model->skeleton());
    if (!found) {
        return std::unexpected(found.error());
    }
    const Keying keying(found->kinds);
    for (cgltf_size index = 0; index < data.animations_count; ++index) {
        // without a skeleton there is no clip to keep the keys, and they are still checked
        v3d::animation::Clip unkept;
        v3d::animation::Clip* clip = model->clips().empty() ? &unkept : &model->clips()[index];
        if (const std::expected<void, v3d::type::Failure> done = readConstraintKeys(data.animations[index], keying, clip); !done) {
            const char* name = data.animations[index].name;
            return v3d::type::fail("the animation '" + std::string(name != nullptr ? name : "") + "': " + done.error().reason);
        }
    }
    return SkeletonConstraints::slide(*found, model->clips(), &model->skeleton());
}

/**
 * The base colour and the name of the image tinting it.
 *
 * @param embedded set to the image when it is stored inside the file instead of named by uri.
 *        The caller decodes it.
 **/
v3d::model::Model::Material readMaterial(const cgltf_material& source, const cgltf_image** embedded) {
    v3d::model::Model::Material material;
    if (source.has_pbr_metallic_roughness == 0) {
        return material;
    }

    const cgltf_pbr_metallic_roughness& pbr = source.pbr_metallic_roughness;
    material.baseColour = glm::vec4(pbr.base_color_factor[0], pbr.base_color_factor[1],
        pbr.base_color_factor[2], pbr.base_color_factor[3]);

    const cgltf_texture* texture = pbr.base_color_texture.texture;
    if (texture == nullptr || texture->image == nullptr) {
        return material;
    }
    if (texture->image->uri != nullptr && std::strncmp(texture->image->uri, DATA_SCHEME.data(), DATA_SCHEME.size()) != 0) {
        // a uri is percent-encoded, and the app resolves the file it names
        std::string decoded(texture->image->uri);
        decoded.resize(cgltf_decode_uri(decoded.data()));
        material.baseColourTexture = decoded;
        return material;
    }

    *embedded = texture->image;
    return material;
}

};  // namespace

/**
 **/
Gltf::Gltf(const boost::shared_ptr<v3d::log::Logger>& logger) :
    Loader(typeid(kind::Model), logger) {
}

/**
 **/
Loaded Gltf::load(std::string_view name) {
    logger()->get()->info("Looking for gltf asset at: {}", name);

    const std::string path(name);
    const std::expected<v3d::interchange::GltfFile, v3d::type::Failure> file = v3d::interchange::GltfFile::open(path);
    if (!file) {
        return std::unexpected(file.error());
    }
    const cgltf_data& data = file->data();

    const std::vector<const cgltf_node*> starts = roots(data);
    const boost::shared_ptr<v3d::model::Model> model = boost::make_shared<v3d::model::Model>();

    // a model has one skeleton, read from the first skin a mesh is bound to
    internal::Rig rig;
    for (const cgltf_node* start : starts) {
        const cgltf_skin* skin = firstSkin(*start);
        if (skin != nullptr && skin->joints_count > 0) {
            if (!bindsEveryJoint(*skin)) {
                return v3d::type::fail("the skin of the gltf asset " + path + " does not give each of its joints an inverse bind matrix");
            }
            model->skeleton() = readSkeleton(*skin, &rig);
            break;
        }
    }

    internal::Dropped dropped;
    if (rig.skin != nullptr) {
        model->clips() = readClips(data, rig, &dropped);
    }
    if (const std::expected<void, v3d::type::Failure> events = readEvents(data, model.get(), &dropped); !events) {
        return v3d::type::fail("the gltf asset " + path + " holds events that cannot be read: " + events.error().reason);
    }

    if (const std::expected<void, v3d::type::Failure> constraints = readConstraints(data, rig, model.get()); !constraints) {
        return v3d::type::fail("the gltf asset " + path + " holds constraints that cannot be read: " + constraints.error().reason);
    }

    std::vector<internal::Bucket> buckets;
    for (const cgltf_node* start : starts) {
        collect(*start, rig, &buckets, &dropped);
    }

    std::vector<boost::shared_ptr<v3d::image::Image>> baseColours;
    std::vector<std::string> textures;

    for (const internal::Bucket& bucket : buckets) {
        v3d::model::Model::Part part;
        part.firstIndex = static_cast<std::uint32_t>(model->indices().size());
        part.material = static_cast<std::uint32_t>(model->materials().size());
        for (const internal::Placed& placed : bucket.primitives) {
            appendPrimitive(placed, rig, model.get(), &dropped);
        }
        part.indexCount = static_cast<std::uint32_t>(model->indices().size()) - part.firstIndex;
        model->parts().push_back(part);

        const cgltf_image* embedded = nullptr;
        model->materials().push_back(bucket.material != nullptr ? readMaterial(*bucket.material, &embedded)
                                                                : v3d::model::Model::Material());
        // decoded while the file is open, since closing it frees the image's bytes
        boost::shared_ptr<v3d::image::Image> pixels;
        if (embedded != nullptr) {
            const std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> decoded = internal::decodeEmbedded(*embedded);
            if (decoded) {
                pixels = *decoded;
            } else {
                textures.push_back("the base colour texture of material " + std::to_string(part.material) +
                    " is left out, because " + decoded.error().reason);
            }
        }
        baseColours.push_back(pixels);
    }

    // the traversal and the primitives above both record what they drop
    std::vector<std::string> notes = notesOf(dropped);
    notes.insert(notes.end(), textures.begin(), textures.end());
    for (const std::string& note : notes) {
        logger()->get()->warn("{}: {}", name, note);
    }

    if (model->empty()) {
        return v3d::type::fail("the gltf asset " + path + " holds no geometry");
    }

    return boost::make_shared<kind::Model>(std::string(name), model, baseColours, notes);
}

};  // namespace v3d::asset::media::loader
