/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene {

/**
 * The numbers of an item that a curve can drive, each named by a path.
 *
 * A 2D joint has translation.x and .y, rotation, scale.x and .y, and shear.x and .y. Its rotation
 * and its shear are angles in degrees, and each is one number, so an angle past a turn stays so.
 *
 * Every other kind has translation.x, .y and .z, rotation.x, .y and .z, and scale.x, .y and .z. A
 * rotation is three Euler angles in degrees, each about its own axis, turned in the item's
 * order. A camera adds lens.fov, lens.extent, lens.near and lens.far. A light adds
 * emission.intensity, emission.red, emission.green, emission.blue, emission.cone and
 * emission.delta.
 *
 * @return the paths of one kind, in that order. A mesh's deformers, a lattice's points and the
 *         constraints that pose an item add more, which depend on the item
 **/
const std::vector<std::string>& properties(item::Item::Kind kind);

/**
 * @return the paths of one item: those of its kind, then those of its deformers' numbers in the
 *         order the deformers run, or those of its points' offsets in the order the points are
 *         numbered. Those of its constraints' numbers come last
 **/
std::vector<std::string> properties(const item::Item& item);

/**
 * @return whether the item declares the path
 **/
bool declares(const item::Item& item, const std::string& path);

/**
 * The values of one item that a curve can drive: its placement, a camera's lens, a light's
 * emission, the numbers of a mesh's deformers, and the points of a lattice. The numbers of the
 * constraints that pose it first are among them. A kind that has no lens or no emission leaves
 * that one at its default.
 *
 * A 2D joint has numbers of its own in place of a placement, and flat holds them. Its placement is
 * that of a new item, and values() and posed() leave it out.
 *
 * order is the item's rotation order, which no curve drives. values() and posed() read and set
 * the rotation's angles in it.
 *
 * The placement is measured in the parent's space, or from the rest of an item that has one, which
 * no curve drives either. stands() is in the parent's space for every item.
 **/
struct Pose {
    /**
     * One number a kind has beside its placement, which a curve can drive: one of a camera's lens,
     * of a light's emission, or of a 2D joint's own.
     *
     * path names it, as properties() lists it. A document stores it in its kind's field of that
     * name, at element, which is 0 for a field of one number. read takes it from a pose, and
     * write puts it into one.
     **/
    struct Property final {
        const char* path;
        const char* field;
        std::size_t element;
        float (*read)(const Pose& pose);
        void (*write)(Pose* pose, float value);
    };

    /**
     * One number of one deformer, by its path.
     **/
    struct Setting final {
        std::string path;
        float value = 0.0F;

        bool operator==(const Setting& other) const = default;
    };

    v3d::type::Transform placement;
    item::Item::Order order = item::Item::Order::XYZ;
    item::Camera::Lens lens;
    item::Light::Emission emission;
    std::vector<Setting> deformers{};     /**< in the order the deformers run **/
    std::optional<v3d::type::Transform> rest{};     /**< a joint's rest, and nothing for any other item **/
    std::optional<item::flat::Pose> flat{};     /**< a 2D joint's numbers, rest and inheritance, and nothing for any other item **/
    std::optional<item::lattice::Cage> cage{};      /**< a lattice's points, and nothing for any other item **/
    item::Item::Numbers constraints{};     /**< the numbers of the constraints that pose the item first **/

    /**
     * @return where the item stands in its parent's space: a joint's placement taken from its rest,
     *         and any other item's placement as it is. A 2D joint's lies in the plane at z = 0, and
     *         leaves out its shear and what it inherits
     **/
    v3d::type::Transform stands() const;
};

/**
 * @return the numbers a kind has beside its placement, in the order properties() lists them. A
 *         mesh, a group, a curve, a joint, a figure and a lattice have none
 **/
std::span<const Pose::Property> added(item::Item::Kind kind);

/**
 * @return the item's values as it holds them
 **/
Pose pose(const item::Item& item);

/**
 * @return a mesh's deformers with the numbers a pose holds. A number the pose does not hold keeps
 *         its value
 **/
deform::Stack deformers(const item::Mesh& mesh, const Pose& pose);

/**
 * @return an item's constraints' numbers with the values a pose holds. A number the pose does not
 *         hold keeps its value, and one the item does not hold is left out
 **/
item::Item::Numbers constraints(const item::Item& item, const Pose& pose);

/**
 * @return the numbers of a pose's constraints, each held within its range
 **/
item::Item::Numbers clamped(item::Item::Numbers numbers);

/**
 * @return whether an item can hold a pose: its lens and its emission are valid, each number of its
 *         deformers and its constraints is within its setting's range, and each of its points is
 *         finite
 **/
bool valid(const item::Item& item, const Pose& pose);

/**
 * The value of every property an item declares, from its kind and its pose.
 *
 * @param near the rotation the Euler angles are taken closest to, in degrees. A rotation is a
 *        quaternion, which many sets of angles give
 **/
std::map<std::string, float> values(item::Item::Kind kind, const Pose& pose, const glm::vec3& near);

/**
 * The value of every property an item declares, as the item holds them.
 **/
std::map<std::string, float> values(const item::Item& item, const glm::vec3& near);

/**
 * The properties whose values differ from one set of an item's values to a second, each as
 * values() gives them. A path the first set lacks has changed. A rotation is changed whole,
 * because its angles are read from one quaternion and a turn about one axis can change all three.
 **/
std::set<std::string> changed(const std::map<std::string, float>& first, const std::map<std::string, float>& second);

/**
 * A pose with some of its properties set. A property that is not named keeps its value, and a
 * path the kind does not declare is ignored. A rotation is set whole, from its named angles and
 * the angles closest to zero for the rest. The values are not checked against their ranges.
 **/
Pose posed(item::Item::Kind kind, Pose pose, const std::map<std::string, float>& values);

/**
 * The rotation of three Euler angles in degrees, one about each of x, y and z, turned in an
 * order.
 **/
glm::quat fromEuler(const glm::vec3& degrees, item::Item::Order order);

/**
 * The Euler angles of a rotation in an order, in degrees, of the two sets of angles that give it
 * and every whole turn of each angle, the set closest to near.
 *
 * A turn of a quarter about the order's middle axis locks it: the first and last axes then turn
 * about the same line, and any split of the turn between them gives the rotation. The angle
 * about the last axis is then taken as 0.
 *
 * Two sets can be as close to near as each other, to within a hundredth of a degree. The one whose
 * middle angle is within a quarter turn of 0, before whole turns are added, is then taken. An angle
 * half a turn from near is taken as the lesser of the two. Rounding in the rotation therefore does
 * not change which set is given at a quarter turn or a half turn.
 **/
glm::vec3 eulerNear(const glm::quat& rotation, const glm::vec3& near, item::Item::Order order);

};  // namespace v3d::editor::scene
