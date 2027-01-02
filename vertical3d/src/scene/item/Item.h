/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 * One thing the scene holds: a mesh, a camera, a light, a group, curves, a joint, a 2D joint, a
 * figure or a lattice.
 *
 * Every kind has two ids, a name, a placement, where it is shown, and an object selection flag.
 * id() is unique within one run of the editor, and a selection names an item by it. The document
 * id is unique within one document and is saved with it, so anything saved that refers to an item
 * names it by that.
 *
 * The placement is local: it is measured in the space of the item's parent, which the scene
 * holds. A joint is an exception: its placement is measured from the rest pose it holds. A 2D joint
 * is another: it has numbers of its own, and its placement is not read. Where the item is in the
 * world comes from the scene's evaluation.
 *
 * An item cannot be copied, because a copy would share its id.
 **/
class Item {
 public:
    /**
     * Which class an item is. as() checks it before it casts.
     **/
    enum class Kind : std::uint8_t { Mesh, Camera, Light, Group, Curve, Joint, Joint2D, Figure, Lattice };

    /**
     * The order an item's rotation turns about its three axes, read from the first letter to
     * the last. XYZ turns about x first, then y, then z, and is the order a new item takes.
     **/
    enum class Order : std::uint8_t { XYZ, XZY, YXZ, YZX, ZXY, ZYX };

    /**
     * Every rotation order, in the order a list offers them.
     **/
    static constexpr std::array<Order, 6> ORDERS = { Order::XYZ, Order::XZY, Order::YXZ, Order::YZX, Order::ZXY, Order::ZYX };

    Item();
    virtual ~Item();
    Item(const Item&) = delete;
    Item& operator=(const Item&) = delete;

    virtual Kind kind() const noexcept = 0;

    /**
     * The item's id within this run of the editor. Each item constructed gets an id no earlier
     * item had, and a later item a larger one.
     **/
    unsigned int id() const noexcept;

    /**
     * The placement, a translation, a rotation and a scale. Each setter moves revision(), a
     * setter that writes what is already there included.
     **/
    const v3d::type::Transform& placement() const noexcept;
    void placement(const v3d::type::Transform& placement) noexcept;

    glm::vec3 translation() const noexcept;
    void translation(const glm::vec3& translation) noexcept;
    glm::quat rotation() const noexcept;
    void rotation(const glm::quat& rotation) noexcept;
    glm::vec3 scale() const noexcept;
    void scale(const glm::vec3& scale) noexcept;

    /**
     * Add an offset to the translation. A drag of the translate manipulator measures a delta,
     * not a destination, so it moves the item through this.
     **/
    void translate(const glm::vec3& offset) noexcept;

    /**
     * The order the rotation's angles turn in. The rotation itself is a quaternion, so the order
     * changes only how it is read as angles, and the setter does not turn the item. The setter
     * moves revision().
     **/
    Order order() const noexcept;
    void order(Order order) noexcept;

    /**
     * @return translation * rotation * scale, the placement as a matrix. For any item but a joint
     *         of either kind that is in the parent's space
     **/
    glm::mat4 matrix() const;

    /**
     * What the item is called. The item itself takes any text, an empty one included. The
     * scene it is added to makes the name unique there, and a script names the item by it. The
     * setter moves revision().
     **/
    const std::string& name() const noexcept;
    void name(const std::string& name);

    /**
     * The item's id within its document, or 0 before the scene first assigns one. The scene
     * assigns it when the item is first added, and the item keeps it after a removal, so an
     * undone creation brings it back unchanged.
     **/
    std::int64_t documentId() const noexcept;
    void documentId(std::int64_t id) noexcept;

    /**
     * A number that moves whenever anything a document saves of the item changes: its
     * placement, where it is shown, what its kind holds, and a mesh's geometry. It never goes
     * down, so a caller that kept it can tell whether the item has changed since. Its selection is
     * not saved, and does not move it.
     **/
    virtual std::uint64_t revision() const noexcept;

    /**
     * Where an item is shown: in the views, and in renders. Both are on for a new item.
     *
     * These are the item's own flags. A child is hidden wherever its parent is, which
     * Scene::shown() works out.
     **/
    struct Shown final {
        bool views = true;    /**< drawn in the views, and picked there **/
        bool renders = true;  /**< written into a render **/

        bool operator==(const Shown&) const = default;
    };

    /**
     * Where the item itself is shown. The setter moves revision().
     **/
    const Shown& shown() const noexcept;
    void shown(const Shown& shown) noexcept;

    /**
     * One number of a constraint, with the range it is kept in.
     **/
    struct Number final {
        float value = 0.0F;
        float minimum = 0.0F;
        float maximum = 1.0F;

        bool operator==(const Number&) const = default;
    };

    /**
     * The numbers of constraints, each by its path, as constraint::List::path() gives it.
     **/
    using Numbers = std::map<std::string, Number>;

    /**
     * The numbers of each constraint that poses this item before any other it poses. The setter
     * moves revision(). Scene::constraints() sets them for an item in a scene, since the scene
     * holds the constraints themselves and the curves that drive the numbers.
     **/
    const Numbers& constraints() const noexcept;
    void constraints(const Numbers& numbers);

    /**
     * Whether the item as a whole is selected, which is object mode selection. A mesh's
     * component selection is held by the scene's Components, keyed by the item, and not by
     * the mesh's geometry.
     **/
    bool selected() const noexcept;
    void selected(bool selected) noexcept;

 protected:
    /**
     * Count a change to what a kind holds, which a subclass's setters make.
     **/
    void changed() noexcept;

 private:
    /**
     * An id no earlier item had, larger than every earlier one.
     **/
    static unsigned int nextId() noexcept;

    unsigned int id_;
    v3d::type::Transform placement_;
    Order order_ = Order::XYZ;
    std::string name_;
    Shown shown_;
    Numbers constraints_;
    bool selected_;
    std::int64_t documentId_;
    std::uint64_t changes_ = 0;
};

/**
 * @return the word for a kind of item, such as "Mesh", which an item with no name is called
 **/
std::string name(Item::Kind kind);

/**
 * @return the name of a rotation order, its three axes in capitals from the one turned first,
 *         such as "XYZ"
 **/
std::string_view name(Item::Order order) noexcept;

/**
 * @return the rotation order a name gives, or nothing for a name that is not one of the six
 **/
std::optional<Item::Order> orderNamed(std::string_view text) noexcept;

/**
 * An item as one kind, or an empty pointer when it is another kind or there is no item.
 *
 * T is Mesh, Camera, Light, Group, Curve, Joint, flat::Joint, flat::Figure or lattice::Lattice,
 * each of which names its own kind as T::KIND.
 **/
template <typename T>
boost::shared_ptr<T> as(const boost::shared_ptr<Item>& item) {
    if (!item || item->kind() != T::KIND) {
        return boost::shared_ptr<T>();
    }
    return boost::static_pointer_cast<T>(item);
}

};  // namespace v3d::editor::scene::item
