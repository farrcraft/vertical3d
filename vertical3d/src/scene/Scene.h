/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "RenderSettings.h"
#include "Timeline.h"
#include "Units.h"
#include "Visitor.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>

namespace v3d::editor::scene {

/**
 * A set of items of any kind, in the order the scene holds them.
 **/
using Items = std::vector<boost::shared_ptr<item::Item>>;

/**
 * A set of mesh items, in the order the scene holds them.
 **/
using Meshes = std::vector<boost::shared_ptr<item::Mesh>>;

/**
 * The curves of one item, each by the path of the property it drives.
 **/
using Curves = std::map<std::string, v3d::animation::Curve>;

/**
 * The materials of a scene, in the order of their names. A material the scene holds never changes.
 * An edit puts another in its place, so a pointer kept from before the edit still holds what the
 * material was.
 **/
using Materials = std::vector<boost::shared_ptr<const v3d::material::Material>>;

/**
 * The image files a scene's figures show, in the order of their names. One the scene holds never
 * changes. An edit puts another in its place, as an edit of a material does.
 **/
using Images = std::vector<boost::shared_ptr<const image::File>>;

/**
 * What the editor is editing: the items of one document, of every kind, in one list.
 *
 * Its cameras are part of the document. They are not the views' cameras: the views own
 * theirs, and engine::CameraProfiles owns the table they are built from.
 *
 * Items are found by their id() rather than by position, so a selection outlives an insertion
 * or a removal. An item holds whether it is selected as a whole, and the scene holds which
 * parts of each mesh item are selected, in components().
 *
 * The scene also gives each item its document id. Ids are never reused within a document, so
 * the scene keeps the next one to give, and a saved document keeps it too.
 *
 * **Names.** No two items in a scene share a name, so a script can name an item by it. An item
 * added with a name another holds takes the lowest free number after it, as "Cube.001" follows
 * "Cube". An item added with no name is called by its kind. A name typed into the properties
 * editor may match another while it is typed, and is made unique when the edit ends.
 *
 * **The hierarchy.** Any item may be the parent of others, and each item has at most one
 * parent, so the items form a set of trees. The scene holds each link, naming both ends by
 * document id, and every link has both ends in the scene. An item's placement is local to its
 * parent. evaluate() composes the world matrices, and every reader takes placement from it.
 *
 * **Materials.** The scene holds its materials in a list apart from its items. A material has no
 * placement and no parent, and is found by its id or its name. No two share an id, and no two
 * share a name. An item and a material may share one. The scene keeps a material that nothing
 * uses. A mesh item names the material of each of its geometry's slots by its id, and a material
 * taken out of the scene is taken off every slot that had it.
 *
 * **Figures and images.** The 2D joints of a figure item are those in an unbroken chain up to it.
 * Its slots stand on them, and its attachments show parts of the image files the scene holds. A
 * slot's joint stays in the figure: a joint that is removed takes its slots with it, and a parent
 * that would take a joint from its slots is refused. An image file is kept when nothing shows it,
 * and stays while something does.
 *
 * **Animation.** The scene holds the curves that drive its items' properties, each by its
 * item's document id and the property's path, and the document's timeline. An item holds only
 * the values the user gave it. An evaluation gives each keyed property its curve's value, and
 * evaluating changes nothing in the scene.
 *
 * **Deformers.** Each mesh item holds a stack of them, and an evaluation gives the geometry each
 * mesh item shows once its deformers have run. The scene holds the kinds there are, and a curve
 * that drives a deformer's number goes when the deformer does. A deformer refers to another item by
 * its document id. While the scene does not have that item the deformer goes on without it, and
 * finds it again when an undo puts it back.
 *
 * **Constraints.** The scene holds them in one list, in the order they are solved, for items of
 * every kind. Each names by document id the items it poses and those it reads. It goes when an
 * item it poses does. While the scene does not have an item it reads it is idle, and it finds the
 * item again when an undo puts it back. A parent that would break one of constraint::Rules is
 * refused.
 *
 * **Pending edits.** A keyed property is pending when its value in its item has changed since
 * the frame was last set, or since the item was added. An evaluation of the current frame shows
 * a pending property's value from the item instead of from the curve. Setting the frame drops
 * every pending edit, and a key at the current frame takes one into its curve. A rotation is
 * pending as a whole.
 *
 * **Revisions.** revision() changes whenever anything the scene shows does, so a reader that
 * keeps what it made from the scene compares revisions to know whether to make it again. The
 * scene keeps its latest evaluation of a frame with the revision it was made at, and an
 * evaluation of the same frame at the same revision is that one again. Any other evaluation
 * computes only what is not kept: the items a change reaches, and at a frame not evaluated since
 * the keyed items, each with what is beneath it. The results of many frames are kept, up to a
 * bound in bytes, and a change drops only those it reaches.
 *
 * The scene is read and changed on one thread. An evaluation is kept by a const method. The
 * evaluator has threads of its own. They never read the scene, and they end with it.
 **/
class Scene final {
 public:
    /**
     * A point in the scene's history. Two scenes never share one, and one scene shows the same
     * thing at two equal revisions.
     *
     * The scene counts its own changes: an item added or removed, a link, a curve, a constraint, a
     * material or an image file. The frame, the timeline, the render settings, the unit and the
     * next document id count too. Its items count theirs, a change to their values or their
     * geometry, which only go up. Between two of the scene's own changes it holds the same items,
     * so the sum of their counts goes up with every change to one.
     **/
    struct Revision final {
        std::uint64_t scene = 0;
        std::uint64_t items = 0;

        bool operator==(const Revision& other) const = default;
    };

    /**
     * One slot of one mesh item, which has a material.
     **/
    struct Worn final {
        boost::shared_ptr<item::Mesh> mesh;
        std::string slot;
    };

    /**
     * An attachment that shows a part of an image file, and its figure.
     **/
    struct Showed final {
        boost::shared_ptr<item::flat::Figure> figure;
        std::int64_t attachment = 0;
    };

    /**
     * An image file as the scene holds it, or why the scene did not take it.
     **/
    using Imaged = std::expected<boost::shared_ptr<const image::File>, v3d::type::Failure>;

    Scene();

    /**
     * @return the scene's revision now
     **/
    Revision revision() const noexcept;

    /**
     * Append an item, give it the next document id if it has none, and give it a name no other
     * item has, as available() makes one from its own. A new figure's default skin is given an id
     * too.
     *
     * @return the id of the item, or 0 for an empty pointer. A selection names an item by
     *         this id.
     **/
    unsigned int add(const boost::shared_ptr<item::Item>& item);

    /**
     * Add an item at a place in the scene's order, 0 for the first, as an undo puts back one that
     * was removed. A place past the end is the end.
     **/
    unsigned int add(const boost::shared_ptr<item::Item>& item, std::size_t place);

    /**
     * Take an item out of the scene, and everything beneath it. The links among them and their
     * curves go too, so adding the items back does not bring back the hierarchy or the keys. A
     * figure that stays loses the slots on each joint that goes, with their attachments. A
     * constraint that poses an item that goes is taken out.
     *
     * @return whether an item of that id was there to remove
     **/
    bool remove(unsigned int id);

    /**
     * Put one item beneath another. The child keeps its local placement, so it moves to
     * wherever that places it under the new parent.
     *
     * @param parent the new parent, or 0 to leave the child with none
     * @return false, changing nothing, when either item is not in the scene, or when the parent is
     *         the child or beneath it. It is false too when cutOff() finds slots or skins that
     *         would lose a joint, or parentable() refuses it
     **/
    bool parent(unsigned int child, unsigned int parent);

    /**
     * @return the item's parent, or an empty pointer when it has none or is not in the scene
     **/
    boost::shared_ptr<item::Item> parent(unsigned int child) const;

    /**
     * @return the items directly beneath one, in the scene's order. An id of 0 gives the
     *         items that have no parent
     **/
    Items children(unsigned int id) const;

    /**
     * @return the item's parent, that item's parent, and so on up to an item with none. It is
     *         empty for an item with no parent or not in the scene
     **/
    Items ancestors(unsigned int id) const;

    /**
     * @return the items of a set that are not beneath any other item of it, in the set's
     *         order. Moving each of these moves the whole set once
     **/
    Items uppermost(const Items& items) const;

    /**
     * @return the item's curves, which are none for an item with no keys or not in the scene
     **/
    Curves curves(unsigned int id) const;

    /**
     * Set the curve that drives one of an item's properties. An empty curve removes it.
     *
     * @return false, changing nothing, when the item is not in the scene or does not declare the
     *         property
     **/
    bool curve(unsigned int id, const std::string& path, const v3d::animation::Curve& curve);

    /**
     * Give an item a rotation order, and the rotation it holds in that order. A rotation with no
     * edit pending stays without one, so a keyed rotation still shows its curves. A pending one
     * stays pending.
     *
     * @return false, changing nothing, when the item is not in the scene
     **/
    bool order(unsigned int id, item::Item::Order order, const glm::quat& rotation);

    /**
     * A joint's rest and the placement it holds, which is measured from that rest. A 2D joint has
     * both in flat, and leaves the other two as they are here.
     *
     * settled is the values of its properties that no edit is pending against. With none, no edit
     * is pending on the joint.
     **/
    struct Resting final {
        v3d::type::Transform rest;
        v3d::type::Transform placement;
        std::optional<item::flat::Pose> flat{};     /**< nothing for a joint that is not a 2D one **/
        std::optional<std::map<std::string, float>> settled{};
    };

    /**
     * @return a joint's rest, its placement and its settled values, which rest() puts back, or
     *         nothing when the scene holds no joint of either kind of that id
     **/
    std::optional<Resting> resting(unsigned int id) const;

    /**
     * Give a joint a rest and a placement, and a 2D joint what it inherits. Its curves are left
     * alone, so they are measured from the new rest.
     *
     * @return false, changing nothing, when the scene holds no joint of either kind of that id,
     *         or valid() of its kind refuses the rest
     **/
    bool rest(unsigned int id, const Resting& resting);

    /**
     * Give a mesh item its deformers. A curve that drives a number of a deformer it no longer has
     * goes. A number it did not have when the frame was last set has no edit pending on it.
     *
     * @return false, changing nothing, when bendable() refuses them
     **/
    bool deformers(unsigned int id, const deform::Stack& deformers);

    /**
     * Whether a mesh item can be given some deformers.
     *
     * @return nothing, or a failure when the scene holds no mesh item of that id, or when the
     *         item's shape would be made from itself through what the deformers refer to
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> bendable(unsigned int id, const deform::Stack& deformers) const;

    /**
     * @return the scene's constraints in the order they are solved, each with the numbers that the
     *         first item it poses holds for it
     **/
    constraint::List constraints() const;

    /**
     * Give the scene its constraints. The first item that each poses holds its numbers, so a curve
     * that drives one is that item's. When another item becomes the first, it takes the numbers,
     * with their curves and with the edits pending on them. A curve that drives a number of a
     * constraint that is gone goes too.
     *
     * A new constraint takes its id from nextDocumentId(), which the caller moves on.
     *
     * @return nothing, or a failure, which changes nothing, when constrainable() refuses them
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> constraints(const constraint::List& list);

    /**
     * @return nothing, or a failure that names the items when the constraints break one of
     *         constraint::Rules
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> constrainable(const constraint::List& list) const;

    /**
     * Whether the scene's constraints allow an item to go beneath another.
     *
     * @param parent what it is to go beneath, or 0 for nothing
     * @return nothing, or a failure that names the items when a chain would no longer hang
     *         together, an item would follow one beneath it, or parent is the child or beneath it
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> parentable(unsigned int child, unsigned int parent) const;

    /**
     * Give a figure its slots, attachments and skins. A new record takes its id from
     * nextDocumentId(), which the caller moves on.
     *
     * @return nothing, or a failure, which changes nothing. It is refused when the scene holds no
     *         figure of that id, or Setup::check() refuses the records for the figure's joints and
     *         the scene's images
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> setup(unsigned int id, const item::flat::Setup& setup);

    /**
     * @return the image files figures show, in the order of their names
     **/
    const Images& images() const noexcept;

    /**
     * @return the image file of that id, or an empty pointer
     **/
    boost::shared_ptr<const image::File> image(const v3d::material::Id& id) const;

    /**
     * @return the image file that holds a part, or an empty pointer when none does
     **/
    boost::shared_ptr<const image::File> imageOf(std::int64_t part) const;

    /**
     * The PNG of every layer the image files have had since the scene was made or last cleared, by
     * its path from the project's directory. A layer that has gone stays in it, because undoing a
     * change can put the layer back.
     **/
    const std::set<std::string>& layersNamed() const noexcept;

    /**
     * Hold an image file, under a name no other has, made as a material's is. An empty name is
     * "Image". One with the nil id is given a new id, and a part with an id of 0 the next document
     * id.
     *
     * @return the file as the scene holds it, or a failure, changing nothing, when the scene holds
     *         one of its id, File::check() refuses it, or a part has an id that is not its own
     **/
    [[nodiscard]] Imaged add(const image::File& file);

    /**
     * Put an image file in the place of the one that has its id, as add() holds one.
     *
     * @return the file as the scene holds it, or a failure, changing nothing, when the scene holds
     *         none of its id, add() would refuse it, or a figure shows a part it no longer has
     **/
    [[nodiscard]] Imaged replace(const image::File& file);

    /**
     * Take an image file out of the scene.
     *
     * @return false, changing nothing, when there is none of that id or a figure shows a part of it
     **/
    bool removeImage(const v3d::material::Id& id);

    /**
     * Every attachment of every figure that shows a part of an image file, in the scene's order.
     **/
    std::vector<Showed> showing(std::int64_t part) const;

    /**
     * The kinds of deformer a mesh item can be given, and a document can be read with. They are the
     * editor's rather than the document's, so clear() keeps them. A new scene has deform::Skin
     * and deform::Blend.
     **/
    const deform::Kinds& kinds() const noexcept;
    deform::Kinds& kinds() noexcept;

    /**
     * @return every frame any of the items has a key on, rising, each once
     **/
    std::vector<float> keyedFrames(const Items& items) const;

    /**
     * Set the current frame, and drop every pending edit, so each keyed property shows its
     * curve again. The items keep the values they hold.
     **/
    void frame(int frame);

    /**
     * The document's frame rate, range and current frame.
     **/
    const Timeline& timeline() const noexcept;
    void timeline(const Timeline& timeline) noexcept;

    /**
     * The interpolation a new key takes, where a key is set on a frame its curve has no key on.
     * It is the user's setting rather than the document's: a saved document does not hold it,
     * clear() keeps it, and no reader of the scene's revision sees it change.
     **/
    v3d::animation::Curve::Interpolation keying() const noexcept;
    void keying(v3d::animation::Curve::Interpolation interpolation) noexcept;

    /**
     * How the document's pictures are rendered.
     **/
    const RenderSettings& renderSettings() const noexcept;
    void renderSettings(const RenderSettings& settings) noexcept;

    /**
     * The unit of length the document measures in.
     **/
    Length length() const noexcept;
    void length(Length unit) noexcept;

    /**
     * Evaluate the current frame, as the views show it: each keyed property takes its curve's
     * value unless an edit to it is pending, and every other property its item's value. Each
     * item's world matrix is its parent's world matrix times its own local one, each parent
     * before its children.
     **/
    evaluation::Evaluation evaluate() const;

    /**
     * Evaluate any frame of the animation, which a pending edit is not part of: each keyed
     * property takes its curve's value there.
     *
     * @throws std::invalid_argument when the frame is not finite
     **/
    evaluation::Evaluation evaluate(float frame) const;

    /**
     * Have the frames after the current one evaluated while the scene is drawn and edited, so that
     * playback finds them kept. It returns at once. Playback calls it for each step while it plays.
     * An edit drops what it reaches of what has begun, as it does of what is kept.
     **/
    void ahead() const;

    /**
     * @return the frames evaluate(frame) computes nothing at, rising. There is none when no curve
     *         drives anything, since every frame then shows the same
     **/
    std::vector<float> keptFrames() const;

    /**
     * @return the item of that id, or an empty pointer
     **/
    boost::shared_ptr<item::Item> item(unsigned int id) const;

    /**
     * @return the item of that name, or an empty pointer
     **/
    boost::shared_ptr<item::Item> named(const std::string& name) const;

    /**
     * A name for an item that no other item in the scene has. The name wanted is kept when it is
     * free. Otherwise a number of three or more digits after its last dot is taken off, and the
     * lowest free one from ".001" is put on. An empty name is the item's kind. A 2D joint of the
     * scene that is named in its rig by its item's name also avoids the names its figure's other
     * joints have there.
     * @param item the item the name is for, whose own name does not count as taken
     **/
    std::string available(const std::string& wanted, const item::Item& item) const;

    /**
     * @return the materials, in the order of their names
     **/
    const Materials& materials() const noexcept;

    /**
     * @return the material of that id, or an empty pointer
     **/
    boost::shared_ptr<const v3d::material::Material> material(const v3d::material::Id& id) const;

    /**
     * @return the material of that name, or an empty pointer
     **/
    boost::shared_ptr<const v3d::material::Material> materialNamed(const std::string& name) const;

    /**
     * Hold a material, under a name no other material has, as available() makes one from its own.
     * One with the nil id is given a new id.
     *
     * @return the material as the scene holds it, or an empty pointer, changing nothing, when the
     *         scene already holds one of its id
     **/
    boost::shared_ptr<const v3d::material::Material> add(const v3d::material::Material& material);

    /**
     * Put a material in the place of the one that has its id, under a name no other material has.
     *
     * @return the material as the scene holds it, or an empty pointer, changing nothing, when the
     *         scene holds none of its id
     **/
    boost::shared_ptr<const v3d::material::Material> replace(const v3d::material::Material& material);

    /**
     * Take a material out of the scene. Every slot of every mesh item that had it then has none.
     *
     * @return whether a material of that id was there to remove
     **/
    bool remove(const v3d::material::Id& id);

    /**
     * A name for a material that no other material in the scene has, made from the name wanted as
     * an item's is. An empty name is "Material".
     * @param id the id of the material the name is for, whose own name does not count as taken.
     *        The nil id is for a material the scene does not hold
     **/
    std::string available(const std::string& wanted, const v3d::material::Id& id) const;

    /**
     * Every slot of every mesh item that has a material, in the scene's order.
     **/
    std::vector<Worn> wearing(const v3d::material::Id& id) const;

    /**
     * A name that is not among those taken. The name wanted is kept when it is free. Otherwise a
     * number of three or more digits after its last dot is taken off, and the lowest free one from
     * ".001" is put on.
     **/
    static std::string unused(const std::string& wanted, const std::unordered_set<std::string>& taken);

    /**
     * @return the mesh item of that id, or an empty pointer when there is none or the item
     *         of that id is another kind
     **/
    boost::shared_ptr<item::Mesh> mesh(unsigned int id) const;

    /**
     * @return every mesh item that shows a geometry, in insertion order. Geometry two or more
     *         items show is shared, and an edit of it changes each of them
     **/
    Meshes sharing(const v3d::brep::BRep* geometry) const;

    /**
     * @return every selected item, of every kind, in insertion order
     **/
    Items selection() const;

    /**
     * @return every selected item of one kind, in insertion order
     **/
    template <typename T>
    std::vector<boost::shared_ptr<T>> selected() const {
        std::vector<boost::shared_ptr<T>> found;
        for (const boost::shared_ptr<item::Item>& item : items_) {
            const boost::shared_ptr<T> kind = as<T>(item);
            if (kind && kind->selected()) {
                found.push_back(kind);
            }
        }
        return found;
    }

    /**
     * @return how many items the scene holds, of every kind
     **/
    std::size_t count() const noexcept;

    /**
     * Drop everything, the hierarchy, the curves, the constraints, the materials and the images
     * with it, as closing a document does. The next document id goes back to 1, and the timeline
     * and the render settings to their defaults.
     **/
    void clear() noexcept;

    /**
     * The document id the next item without one is given, or the next deformer, constraint, record
     * of a figure or part of an image file. Reading a document sets it to the document's own,
     * which is above every id the document has held.
     **/
    std::int64_t nextDocumentId() const noexcept;
    void nextDocumentId(std::int64_t id) noexcept;

    /**
     * @return every item, of every kind, in insertion order
     **/
    const Items& items() const noexcept;

    /**
     * Where an item is shown once its ancestors are counted: in the views while it and every
     * item above it are, and in renders likewise. Neither, for an item not in the scene, or for one
     * that is or is beneath a joint its figure's skin leaves out.
     **/
    item::Item::Shown shown(unsigned int id) const;

    /**
     * Which items a walk visits: all of them, those shown in the views, or those shown in
     * renders. The last two leave out the joints that a figure's skin does, as shown() has it. A
     * walk that leaves an item out leaves out everything beneath it too.
     **/
    enum class Showing : std::uint8_t { Every, Views, Renders };

    /**
     * Walk the items depth first, each through the visit() for its kind, with what an
     * evaluation of the current frame found for it. Each parent comes before its children, and
     * siblings come in insertion order.
     **/
    void accept(Visitor* visitor, Showing showing = Showing::Every) const;

    /**
     * Walk the items as accept(visitor) does, with what a given evaluation of the scene found.
     **/
    void accept(Visitor* visitor, const evaluation::Evaluation& evaluation, Showing showing = Showing::Every) const;

    /**
     * Which parts of each mesh item are selected. Removing an item, or clearing the scene,
     * drops its parts too.
     **/
    item::Components& components() noexcept;
    const item::Components& components() const noexcept;

    /**
     * Clear the selection of every item, and of every component of every mesh.
     **/
    void deselect() noexcept;

    /**
     * Clear the component selection of every mesh, and leave the items selected. A select
     * mask change does this, because components of one kind mean nothing to an operation
     * working on another.
     **/
    void deselectComponents() noexcept;

    /**
     * Clear the component selection of every mesh item that shows a geometry. A change to the
     * geometry's numbering does this, since an index could name another part afterwards.
     **/
    void deselectComponents(const v3d::brep::BRep* geometry) noexcept;

 private:
    /**
     * The items beneath each parent, named by its document id, in the scene's order. The items
     * with no parent are under 0.
     **/
    using Tree = std::unordered_map<std::int64_t, Items>;

    /**
     * What one walk is given: the visitor, the evaluation it reads, the tree, which items it
     * visits, and the document ids of the joints the figures' skins leave out.
     **/
    struct Walk final {
        Visitor* visitor;
        const scene::evaluation::Evaluation& evaluation;
        const Tree& tree;
        Showing showing;
        std::set<std::int64_t> leftOut;
    };

    /**
     * Visit one item through the visit() for its kind, then everything beneath it. An item the
     * walk does not show is left out with everything beneath it.
     **/
    static void walk(const Walk& walk, const boost::shared_ptr<item::Item>& item);

    /**
     * Take a material out of the list and count the change, leaving the slots that name it.
     *
     * @return whether a material of that id was there to take
     **/
    bool take(const v3d::material::Id& id);

    /**
     * Put a material that nothing else holds in the list, at its name's place, and count the
     * change. It is given an id first when it has none, and a name no other has.
     **/
    boost::shared_ptr<const v3d::material::Material> hold(const boost::shared_ptr<v3d::material::Material>& held);

    /**
     * Put an image file in the list, at its name's place, and count the change. One of its id
     * that is there goes. add() says what is given and refused.
     **/
    Imaged hold(const image::File& file);

    /**
     * Take constraints that keep to the rules.
     **/
    void constrain(const constraint::List& list);

    /**
     * Take out each constraint that poses an item that is about to go.
     *
     * @param gone the items' document ids, which are still in the scene
     **/
    void unconstrain(const std::unordered_set<std::int64_t>& gone);

    /**
     * Give a figure records made from its own, which it always takes.
     **/
    static void put(item::flat::Figure* figure, const item::flat::Setup& setup);

    /**
     * The item of a document id, or an empty pointer.
     **/
    boost::shared_ptr<item::Item> document(std::int64_t id) const;

    /**
     * Evaluate a frame, with the pending edits or without them: the evaluation kept, when it is
     * of that frame made that way at the revision the scene is at, and a new one kept otherwise.
     **/
    evaluation::Evaluation evaluated(float frame, bool pending) const;

    /**
     * Tell the evaluator what the items hold now, unless it was told at this revision. An item
     * changes without the scene being told, so each one's values are read again.
     **/
    void tell(const Revision& now) const;

    /**
     * @return the paths of an item's properties whose values have changed since it was last
     *         settled. A changed rotation names all three of its angles
     **/
    std::set<std::string> edited(const item::Item& item) const;

    /**
     * Remember an item's values as they stand, which no edit is pending against.
     **/
    void settle(const item::Item& item);

    /**
     * Count one of the scene's own changes. The count is taken from one shared by every scene,
     * so no two scenes share a revision.
     **/
    void revise() noexcept;

    /**
     * The latest evaluation, with the frame it is of, whether it shows the pending edits, and
     * the revision it was made at.
     **/
    struct Evaluated final {
        Revision revision;
        float frame = 0.0F;
        bool pending = false;
        scene::evaluation::Evaluation evaluation;
    };

    Items items_;
    // each item by its id, and by its document id
    std::unordered_map<unsigned int, boost::shared_ptr<item::Item>> ids_;
    std::unordered_map<std::int64_t, boost::shared_ptr<item::Item>> documents_;
    // each child's parent, both named by document id
    std::unordered_map<std::int64_t, std::int64_t> parents_;
    // each animated item's curves, by its document id
    std::map<std::int64_t, Curves> curves_;
    // each item's values when the frame was last set or the item was added, by document id
    std::unordered_map<std::int64_t, std::map<std::string, float>> settled_;
    // in the order of their names
    Materials materials_;
    // in the order of their names
    Images images_;
    std::set<std::string> layersNamed_;
    deform::Kinds kinds_;
    // the first item each one poses holds its numbers, so those here are not read
    constraint::List constraints_;
    Timeline timeline_;
    v3d::animation::Curve::Interpolation keying_ = v3d::animation::Curve::Interpolation::Bezier;
    RenderSettings renderSettings_;
    Length length_ = Length::Metre;
    std::int64_t nextDocumentId_ = 1;
    item::Components components_;
    std::uint64_t changes_ = 0;
    // told of every link and curve as it is set, and of the items' values at each evaluation
    mutable evaluation::Evaluator evaluator_;
    mutable std::optional<Revision> told_;      // the revision the evaluator was last told the items at
    mutable std::optional<Evaluated> evaluated_;
};

};  // namespace v3d::editor::scene
