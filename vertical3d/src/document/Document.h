/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/log/Logger.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Attribute.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/blend/Change.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/command/constraint/Ready.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Outlining.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/command/figure/Picture.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/lattice/Change.h>
#include <vertical3d/src/command/Look.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Pattern.h>
#include <vertical3d/src/command/Modelling.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/TextureSet.h>
#include <vertical3d/src/command/Topology.h>
#include <vertical3d/src/command/Uvs.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/scene/exchange/painted/again/ByHand.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/CurveKey.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/store/Project.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Outcome.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::document {

/**
 * The document the editor edits: the scene, its history, and the project it is kept in, with
 * the saved position, the autosave and the recovery that go with them.
 *
 * Every change a user can ask for is an operation here. An operation applies itself, records
 * itself in the history, and says what it did. What it acts on is named in its arguments or
 * in its name, so a menu, a binding and a console that call one get the same change. An
 * operation that cannot run changes nothing and says why.
 *
 * Opening, saving and recovering are not recorded in the history, so they are not operations.
 * Each returns why it could not, which names the file, and changes nothing when it cannot.
 *
 * A gesture is not an operation, because it changes the document as the cursor moves. A tool
 * records a gesture in history() when it ends.
 **/
class Document final {
 public:
    /** The primitives createPrimitive() makes. **/
    enum class Primitive : std::uint8_t { Cube, Plane, Cylinder, Cone };

    /**
     * @param project the directory of the project the document starts as, which is not read
     **/
    Document(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& project);

    const boost::shared_ptr<scene::Scene>& scene() const noexcept;
    const boost::shared_ptr<command::Stack>& history() const noexcept;
    const boost::shared_ptr<store::Project>& project() const noexcept;

    /**
     * @return whether the document has changes no save kept
     **/
    bool dirty() const noexcept;

    /**
     * Put a new item into the scene.
     * @param name what the history calls the change
     **/
    Outcome create(const boost::shared_ptr<scene::item::Item>& item, const std::string& name);
    Outcome createPrimitive(Primitive primitive);

    /**
     * Make a camera or a light where a view is, facing the way it looks.
     **/
    Outcome createCamera(const v3d::type::camera::Profile& at, scene::item::Camera::Projection projection);
    Outcome createLight(const v3d::type::camera::Profile& at, scene::item::Light::Type type);

    /**
     * Make one curve of a type at the origin.
     **/
    Outcome createCurve(scene::item::CurveType type);

    /**
     * Make a lattice of size 1 at the origin.
     * @param cage its points
     **/
    Outcome createLattice(const scene::item::lattice::Cage& cage);

    /**
     * Make a joint, at a rest measured in its parent's space.
     * @param parent the item it goes beneath, or none
     **/
    Outcome createJoint(const boost::shared_ptr<scene::item::Item>& parent, const glm::vec3& translation);

    /**
     * Make a 2D joint, at a rest measured in its parent's plane.
     * @param parent the item it goes beneath, or none
     **/
    Outcome createJoint(const boost::shared_ptr<scene::item::Item>& parent, const glm::vec2& translation);

    /**
     * Set what 2D joints take from the 2D joint above each, as one change.
     * @param keepPlace whether each joint's rest is changed so that it stands where it did at the
     *        current frame. Otherwise its rest is kept and it can move
     **/
    Outcome inherit(const scene::Items& items, scene::item::flat::Inherit inherit, bool keepPlace);

    /**
     * Set the name a 2D joint has in its rig. One that another joint of its figure has is given a
     * number, as Scene::unused() gives it. An empty name leaves the rig to name it as the item is.
     **/
    Outcome rigName(const boost::shared_ptr<scene::item::Item>& item, const std::string& name);

    /**
     * Set how far the bones of joints run, as one change. Nothing moves.
     * @param length a length from 0
     **/
    Outcome boneLength(const scene::Items& items, float length);

    /**
     * Make the pose joints have at the current frame their rest, as one change. A joint with keys
     * keeps either its keys, which are then measured from the new rest, or its motion. Joints that
     * stand at their rest already change nothing, and that is not a refusal.
     **/
    Outcome rest(const scene::Items& items, command::Rest::Keep keep);

    /**
     * Make a cut-out figure with one joint, which becomes the selection. The rig names the joint
     * "root".
     * @param name what the figure is called, or empty for "Figure"
     **/
    Outcome createFigure(const std::string& name);

    /**
     * Make a cut-out figure from the layers of a PSD or a PSB, as one change: a slot and a region
     * for each on one joint, as scene::exchange::painted::figureOf() makes them. The figure becomes
     * the selection. Each layer is written as a PNG among the project's layers, where it stays when
     * the figure is undone. What the figure does not show as it was painted is logged as a warning,
     * and is in the outcome's notes.
     *
     * It is refused when a figure shows a layer of the file already. Layers that nothing shows any
     * more are replaced in the file's record.
     *
     * @param file the painted file, whole or from the project's directory
     * @param name what the figure is called, or empty for the file's name
     * @param pixelsPerUnit how many pixels make a unit, or nothing for the number the file's record
     *        has, or 100 without one
     **/
    Outcome createFigureFrom(const std::string& file, const std::string& name, std::optional<float> pixelsPerUnit);

    /**
     * Do a change to a figure's slots or regions, which one of the functions of command::figure
     * made, as one change.
     **/
    Outcome figure(const command::figure::Change::Made& made);

    /**
     * Do a change to the record of an image file, which one of the functions of command::image
     * made, as one change.
     **/
    Outcome image(const command::image::Change::Made& made);

    /**
     * Have an image file's record name another file, as one change. A relative one is from the
     * project's directory. The file is read for its size, but for a record with layers. That file
     * only has to be there, and the record keeps the size of the painting its layers were read
     * from.
     **/
    Outcome moveImage(const command::image::Change::Subject& subject, const std::string& file);

    /**
     * Read the painted file of a record again, as one change to the record and to the figures that
     * show it, as scene::exchange::painted::again::Reading has it. Each layer that was painted over
     * is written as a PNG among the project's layers, where it stays when the change is undone. The
     * outcome's notes, which are logged as warnings too, say what is new, what is missing and what
     * is not shown as it was painted.
     *
     * It is refused for a record with no layers, and for a file whose layers cannot be read.
     *
     * @param subject the record. Its part is not read
     **/
    Outcome readAgain(const command::image::Change::Subject& subject);

    /**
     * Read the painted file of a record again, and give a part the layer that another part has. The
     * other part takes the layer this one had. When this one had none, the other is marked missing.
     * It is taken out instead, with what shows it, when
     * scene::exchange::painted::again::supersedes() says that this one takes its place.
     *
     * It is refused as readAgain() is, and when either part is no layer or the file has none for
     * the other.
     *
     * @param subject the record, and the part that takes the layer
     * @param from the name of the part that has the layer
     **/
    Outcome matchLayer(const command::image::Change::Subject& subject, const std::string& from);

    /**
     * Read the painted file of a record again, and take the layer of a part for a new one. The part
     * is marked missing, and keeps what shows it and the picture it has.
     *
     * It is refused as readAgain() is, and when the file has no layer for the part.
     *
     * @param subject the record, and the part that loses its layer
     **/
    Outcome splitLayer(const command::image::Change::Subject& subject);

    /**
     * Set whether the scene's lights light a figure in a render, as one change.
     **/
    Outcome light(const boost::shared_ptr<scene::item::flat::Figure>& figure, bool lit);

    /**
     * Read image files, and give each a slot and a region of its own on a joint of a figure, in the
     * order given, as one change. A relative file is read from the project's directory. When one
     * cannot be read, none is added.
     **/
    Outcome addImages(const boost::shared_ptr<scene::item::flat::Joint>& joint, const std::vector<std::string>& files);

    /**
     * Read image files, and add a region that shows them in turn to a slot.
     * @param name what the region is called, or empty for the first file's name
     **/
    Outcome addRegion(const command::figure::Change::Subject& subject, const std::vector<std::string>& files, const std::string& name);

    /** What showImages() changes of a region. **/
    struct Shown final {
        std::vector<std::string> files{};       /**< the images of its sequence, or none to keep those it has **/
        std::optional<std::size_t> shown{};     /**< the place of the one shown at rest **/
        bool resize = false;                    /**< whether it takes the size its image has now **/
    };

    /**
     * Set the images a region shows, which of them is shown at rest, or its size from it.
     **/
    Outcome showImages(const command::figure::Change::Subject& subject, const Shown& shown);

    /**
     * Trace what a region or a mesh shows, from its image file as it is now.
     **/
    Outcome traceMesh(const command::figure::Change::Subject& subject, const command::figure::mesh::Outlining& outlining);

    /**
     * Add a mesh linked to one of a figure.
     * @param linking where it goes, whose pictures are not read
     * @param files the image files it shows, or none for those of its source
     **/
    Outcome linkMesh(const command::figure::Change::Subject& subject, const command::figure::Linking& linking, const std::vector<std::string>& files);

    /**
     * Copy items with everything beneath them, or delete them, as one change. The slots on a joint
     * go with it.
     *
     * @param slots slots of figures to copy or delete in the same change, whose joints stay. One on
     *        a joint that goes with the items goes with its joint
     **/
    Outcome duplicate(const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots = {});
    Outcome remove(const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots = {});

    /**
     * Move slots in the setup draw order of their figures, as one change.
     **/
    Outcome drawOrder(const std::vector<scene::item::flat::SlotSet>& slots, command::figure::order::Toward toward);

    /**
     * Gather items beneath a new group. A joint that slots stand on cannot be one of them.
     **/
    Outcome group(const scene::Items& items);

    /**
     * Hide items from the views as one change. What they hide is deselected.
     **/
    Outcome hide(const scene::Items& items);

    /**
     * Show items in the views as one change. An item beneath one that is hidden stays hidden.
     **/
    Outcome show(const scene::Items& items);

    /**
     * Show every item hidden from the views as one change.
     **/
    Outcome showAll();

    /**
     * Show only some items in the views, as one change. The items and every item above them are
     * shown, so that the items show. What is beneath them keeps its own flags, and every other
     * item is hidden.
     **/
    Outcome isolate(const scene::Items& items);

    /**
     * Read a glTF file (.gltf, .glb) or a USD stage (.usd, .usda, .usdc, .usdz), and put its
     * scene into the document as one change. Its nodes become items, with their hierarchy and
     * their keys, and the items at the top become the selection. Its materials become the
     * scene's, and the meshes wear them. An image within the file is written into the project's
     * folder TEXTURES, where it stays when the import is undone. A cut-out rig becomes a figure,
     * keyed by one of its clips. What the file holds that the scene cannot is logged as a warning.
     *
     * @param clip the clip that keys the figures, or empty for the first of each. A file with no
     *        figure that has it is refused
     **/
    Outcome importScene(const boost::filesystem::path& file, const std::string& clip = "");

    /**
     * Where a project keeps the images an import finds within a file, from its directory. An
     * import that has one to write makes the folder when it is missing.
     **/
    static const char* const TEXTURES;

    /** Which texture set readTextures() reads, and what it is read into. **/
    struct Textures final {
        std::string preset{};  /**< the preset to read by, or empty for the default that suits it **/
        std::string set{};     /**< the set's name, which only a folder of several needs **/
        command::TextureSet::Target into{};
    };

    /**
     * Read a texture set into a new material or one of the scene's, and give the material to the
     * items that are to wear it, as one change. It is read from its folder or one image of it.
     * The presets are the defaults and those in the project's own folder. What the set holds that
     * the material cannot is logged as a warning, and so is a preset of the project's that is not
     * sound.
     **/
    Outcome readTextures(const boost::filesystem::path& from, const Textures& textures);

    /**
     * Where a project keeps its texture presets, from its directory.
     **/
    static const char* const TEXTURE_PRESETS;

    /**
     * Key every property of each item at a frame.
     **/
    Outcome key(const scene::Items& items, int frame);

    /**
     * Turn auto key on or off. While it is on, an edit to a number a curve can drive keys that
     * number at the current frame, in the same change. Setting it as it is changes nothing.
     **/
    Outcome autoKey(bool on);

    /**
     * Take a new frame rate and range. The frame stays where it is, held within the new range.
     * The same rate and range change nothing, and a rate that is not a positive number or a
     * range that runs backwards is refused.
     **/
    Outcome timing(float rate, int start, int end);

    /**
     * Move keys along by whole frames, or delete them. A key is every key one item has on one
     * frame. A key no curve has is skipped, and with none left nothing changes.
     **/
    Outcome moveKeys(const std::vector<scene::FrameKey>& keys, int offset);
    Outcome deleteKeys(const std::vector<scene::FrameKey>& keys);

    /**
     * Give one of an item's curves new keys, as a graph's drag leaves it. A path the item has no
     * curve on, or a curve the same as the one it has, changes nothing.
     **/
    Outcome reshape(unsigned int item, const std::string& path, const v3d::animation::Curve& curve);

    /**
     * Give keys an interpolation, as one change. A key whose path is empty is every key its item
     * has on its frame. A key the scene does not hold is refused, and then nothing changes. Keys
     * that all have the interpolation already change nothing, which is not a refusal.
     **/
    Outcome interpolate(const std::vector<scene::CurveKey>& keys, v3d::animation::Curve::Interpolation interpolation);

    /**
     * Take new render settings. The same settings change nothing.
     **/
    Outcome settings(const scene::RenderSettings& settings);

    /**
     * Put an item beneath another, or beneath none. It keeps its place in the world. An item
     * cannot go beneath itself or what is beneath it, and one already there changes nothing. A
     * joint that goes to another figure takes the slots on it along. One that slots stand on cannot
     * leave for anywhere else, and neither can one whose slots show what a skin but the default one
     * holds.
     * @param parent what it goes beneath, or empty for none
     **/
    Outcome reparent(const boost::shared_ptr<scene::item::Item>& item, const boost::shared_ptr<scene::item::Item>& parent);

    /**
     * Show items in renders or leave them out, as one change, leaving what the views show alone.
     **/
    Outcome renders(const scene::Items& items, bool shown);

    /**
     * Take a new unit of length for the scene. The unit it has changes nothing.
     **/
    Outcome units(scene::Length unit);

    /**
     * Give each mesh item that shares its geometry a copy of its own, as one change, so an edit
     * of it changes no other item. When every item that shows a geometry is given, the first
     * keeps it. An item that shares nothing is left alone.
     **/
    Outcome makeUnique(const scene::Items& items);

    /**
     * Give items a rotation order, as one change. Keeping the angles turns each item through its
     * angles in the new order, and leaves its keys. Keeping the pose leaves each item where it is,
     * and keys its rotation keys again in the new order. An item that turns in the order already
     * is left alone.
     **/
    Outcome reorder(const scene::Items& items, scene::item::Item::Order order, command::Reorder::Keep keep);

    /**
     * Set items' placements to values, as one change, keyed when auto key is on. A value left out
     * keeps what each item shows. When one item cannot take the values, none is placed. Items that
     * stand where the values put them already change nothing, and that is not a refusal.
     **/
    Outcome place(const scene::Items& items, const command::Placing& placing);

    /**
     * Give an item a name, as one change. A name another item has takes the lowest free number
     * after a dot, as Scene::available() makes it. A name the item has already changes nothing,
     * and that is not a refusal.
     **/
    Outcome rename(const boost::shared_ptr<scene::item::Item>& item, const std::string& name);

    /**
     * Set one number a curve can drive on items, by its path, as one change, keyed when auto key
     * is on. Each item starts from what the current frame shows. Every item must declare the
     * path, and must be able to hold the value, or nothing is set. Items
     * that hold the value already change nothing, and that is not a refusal.
     **/
    Outcome set(const scene::Items& items, const std::string& path, float value);

    /**
     * Do a change to a mesh item's deformers, which one of command::Deform's functions made, as one
     * change. set() sets a deformer's number, by its path.
     **/
    Outcome deform(const command::Deform::Made& made);

    /**
     * Do a change to the scene's constraints, which one of command::constraint::Change's functions
     * made, as one change. set() sets a constraint's number, by its path, on the first item it
     * poses.
     **/
    Outcome constrain(const command::constraint::Change::Made& made);

    /**
     * Have items follow another, as command::constraint::make() worked out, as one change.
     **/
    Outcome constrain(const std::expected<command::constraint::Ready, v3d::type::Failure>& made);

    /**
     * Add a deformer of a kind to each of some mesh items, as one change. Each is where
     * command::Deform::add() puts it.
     *
     * @param name what each is called, made unique in its stack
     **/
    Outcome addDeformer(const scene::Meshes& meshes, const std::string& kind, const std::string& name);

    /**
     * Do a change to what a skin follows, which one of command::skin::Change's functions made, as
     * one change.
     **/
    Outcome deform(const command::skin::Change::Made& made);

    /**
     * Do a change to a mesh item's blend shapes or to the targets of its geometry, which one of
     * command::blend::Change's functions made, as one change.
     **/
    Outcome deform(const command::blend::Change::Made& made);

    /**
     * Do a change to a lattice or to what bends by one, which one of the functions of
     * command::lattice made, as one change.
     **/
    Outcome deform(const command::lattice::Made& made);

    /**
     * Do a change to a geometry's weight groups or to its points' weights, which one of the
     * functions of command::weight made, as one change, for every item that shares the geometry.
     **/
    Outcome weigh(const command::weight::Change::Made& made);

    /**
     * Put a change to the chains joints make, which one of the functions of command::chain made and
     * did, in the history.
     **/
    Outcome link(const command::chain::Made& made);

    /**
     * The modelling operations, on the scene's selected parts: split the selected edges at their
     * middles, split a face between its two selected vertices, merge the selected vertices,
     * and extrude or inset the selected faces. Each carries the blend shapes' targets of the
     * geometry it changes, and says how many it carried. It names the wraps that do not fit the
     * geometry after it.
     **/
    Outcome splitEdges();
    Outcome splitFace();
    Outcome mergeVertices();
    Outcome extrudeFaces();
    Outcome insetFaces();

    /**
     * Move the selected parts of one kind by an offset in each item's own space, as one change,
     * as a manipulator's drag moves them. An edge brings its two vertices and a face its loop's,
     * and each vertex moves once. The faces around a moved vertex take their new normals.
     **/
    Outcome moveParts(scene::item::Component kind, const glm::vec3& offset);

    /**
     * The attribute operations, on the scene's selected parts. They make faces flat or smooth,
     * make edges sharp or smooth, give edges or vertices a crease sharpness, and paint vertices
     * or faces an opaque, linear colour. Parts that hold the value already change nothing, and
     * that is not a refusal.
     **/
    Outcome shade(bool flat);
    Outcome sharpen(bool sharp);
    Outcome crease(scene::item::Component kind, float sharpness);
    Outcome colour(scene::item::Component kind, const glm::vec3& colour);

    /**
     * Lay the selected faces of each selected mesh flat in a rectangle of the texture, as
     * command::projectUvs() does.
     **/
    Outcome projectUvs(const command::UvRect& rect);

    /**
     * Make a material whose surface is OpenPBR Surface with no input set, under a name no other
     * material has.
     * @param name what it is called, or empty for "Material"
     **/
    Outcome createMaterial(const std::string& name);

    /**
     * Copy a material under the next free name after its own, rename one, or delete one. A deleted
     * material is taken off every face that wears it, and undo gives it back.
     **/
    Outcome duplicateMaterial(const v3d::material::Id& material);
    Outcome renameMaterial(const v3d::material::Id& material, const std::string& name);
    Outcome deleteMaterial(const v3d::material::Id& material);

    /**
     * Set what feeds one input of a material, or with no input, clear it so it takes its default.
     * An input that would give the material a fault it does not have is refused.
     **/
    Outcome setMaterialInput(const v3d::material::Id& material, const command::Material::Address& address,
        const std::optional<v3d::material::Input>& input);

    /**
     * Change a material's pattern nodes, each as one change: add one, delete some, rename one,
     * move some and change the links between them, as command::Pattern does.
     **/
    Outcome addPatternNode(const v3d::material::Id& material, const command::Pattern::Node& node);
    Outcome removePatternNodes(const v3d::material::Id& material, const std::vector<command::Pattern::Address>& nodes);
    Outcome renamePatternNode(const v3d::material::Id& material, const std::string& node, const std::string& name);
    Outcome movePatternNodes(const v3d::material::Id& material, const std::vector<command::Pattern::Place>& places);
    Outcome linkPatterns(const v3d::material::Id& material, const command::Pattern::Links& links);

    /**
     * Give each mesh item among some items a material on every face, as one change. Items that
     * share a mesh's geometry and are not given keep what they wear. Items that wear the material
     * already change nothing, and that is not a refusal.
     * @param material the material's id, or the nil id to leave the items with none
     **/
    Outcome assignMaterial(const scene::Items& items, const v3d::material::Id& material);

    /**
     * Give the selected faces of each selected mesh item a material, as one change. Another item
     * that shares the geometry keeps what it wears on them.
     * @param material the material's id, or the nil id to leave the faces with none
     **/
    Outcome assignMaterialToFaces(const v3d::material::Id& material);

    /**
     * Rename a material slot of a mesh item's geometry, or take it out, as one change, for every
     * item that shares the geometry. A name another slot has takes the lowest free number after a
     * dot. The faces of a slot taken out are in none.
     **/
    Outcome renameSlot(const boost::shared_ptr<scene::item::Mesh>& item, const command::Look::Renaming& renaming);
    Outcome removeSlot(const boost::shared_ptr<scene::item::Mesh>& item, const std::string& slot);

    /**
     * Step the history one command back or forward.
     **/
    Outcome undo();
    Outcome redo();

    /**
     * Make a frame the current one, held within the timeline's range. Every pending edit to a
     * keyed property is dropped. A frame is not a change to the document, so it is not
     * recorded.
     **/
    void goTo(int frame);

    /**
     * Read a project over the document. The history describes the scene it replaces, so it is
     * cleared, and the new document counts as saved.
     * @param manifest the project's manifest
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> open(const boost::filesystem::path& manifest);

    /**
     * Write the document to its project, or to a new one it is then kept in. The images its figures
     * show stay where they are, so in a new project their paths are changed to go on naming them.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> save();
    [[nodiscard]] std::expected<void, v3d::type::Failure> saveAs(const boost::filesystem::path& directory);

    /**
     * Autosave the document while it has changes, once every autosaveInterval milliseconds. An
     * autosave that fails is logged as a warning, and the next one tries again.
     * @param delta milliseconds since the last call
     **/
    void tick(unsigned int delta);

    /**
     * How often an autosave runs while the document has changes, in milliseconds.
     **/
    static constexpr unsigned int autosaveInterval = 60000;

    /**
     * @return whether the project's autosave holds changes no save kept
     **/
    bool recoverable() const;

    /**
     * Read the autosave over the document. What it holds is not what the project holds, so the
     * document is dirty after it.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> recover();

    /**
     * Throw the autosave away, so it is not offered again.
     **/
    void discardRecovery();

    /**
     * The editor is closing. A document with nothing unsaved leaves nothing to recover. One with
     * changes keeps its autosave, so they are offered back at the next start.
     **/
    void close();

    /**
     * Write the scene as RIB for the offline renderer, seen from a camera.
     * @param picture the picture the RIB names, which rendering it writes
     **/
    Outcome exportRib(const boost::filesystem::path& file, const v3d::type::camera::Profile& from,
        const std::string& picture);

    /**
     * Write the scene as a glTF file (.gltf, .glb) or a USD stage (.usda, .usdc, .usd, .usdz),
     * the format chosen by the file's extension. A stage is written in the scene's unit, and a
     * glTF file in metres. The directory is made if it is missing. What the scene holds that the
     * file cannot is logged as a warning, and counted in what the export says.
     **/
    Outcome exportScene(const boost::filesystem::path& file);

 private:
    /**
     * Read the painted file of a record again, as readAgain() describes.
     * @param name what the change is called, which begins a refusal
     * @param byHand what the artist says of one layer, or none to match every layer alone
     **/
    Outcome reread(const command::image::Change::Subject& subject, const std::string& name,
        const std::optional<scene::exchange::painted::again::ByHand>& byHand);
    /**
     * What an operation is called, which begins what it says when there was nothing to change,
     * and what it says when it made the change.
     **/
    struct Said final {
        std::string name;
        std::string done;
    };

    /**
     * Makes a change to some slots of a figure.
     **/
    using OnSlots = std::function<command::figure::Change::Made(const command::figure::Change::Subject& subject, const std::set<std::int64_t>& slots)>;

    /**
     * Makes the change of the items that goes with it, on the scene as the slots' changes leave it,
     * or null for none.
     **/
    using OnItems = std::function<boost::shared_ptr<command::Command>()>;

    /**
     * Do a change to slots and one to items as one, called name. A slot whose joint is one of the
     * items, or is beneath one, is left to the change of the items.
     * @param said what the change of the items did, in words, which is read once it is done
     **/
    Outcome together(const std::string& name, const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots, const OnSlots& onSlots,
        const OnItems& onItems, const std::function<std::string()>& said);

    using Pictures = std::expected<std::vector<command::figure::Picture>, v3d::type::Failure>;

    /**
     * Read image files for a figure to show.
     * @param files each from the project's directory, or whole
     **/
    Pictures pictures(const std::vector<std::string>& files) const;

    /**
     * @return a count of items, singular for one: "1 item", "3 items"
     **/
    static std::string items(std::size_t count);

    /**
     * @return names in one line, parted by commas
     **/
    static std::string joined(const std::vector<std::string>& names);

    /**
     * @return why a joint cannot leave its figure, naming the slots and the skins that would lose a
     *         joint
     **/
    static std::string bearing(const scene::item::Item& joint, const scene::CutOff& cut);

    /**
     * @return a count of keys, singular for one: "1 key", "3 keys"
     **/
    static std::string keys(std::size_t count);

    /**
     * @return a kind's name with each word begun in capitals, as a new item is named: "point light"
     *         is "Point Light"
     **/
    static std::string titled(const std::string& kind);

    /**
     * Show items in the views or hide them there, leaving what they render alone.
     * @param said what the operation is called, which begins a refusal, and what it says done
     * @param unchanged why it refused when no item given changes
     **/
    Outcome inViews(const scene::Items& items, bool shown, const Said& said, const std::string& unchanged);

    /**
     * Do a change and record it in the history, as every operation but a modelling one does.
     * @param said what it says it did, worked out once the change is done, as a count of the
     *        scene's items is
     **/
    Outcome commit(const boost::shared_ptr<command::Command>& command, const std::function<std::string()>& said);

    /**
     * Do a change and record it in the history.
     * @param said what it says it did
     **/
    Outcome commit(const boost::shared_ptr<command::Command>& command, const std::string& said);

    /**
     * Do a change to what meshes wear and record it, or say why there was none.
     * @param said what it says when it is refused, and when it is done
     * @param unchanged what it says when the change changes nothing
     **/
    Outcome wear(const command::Look::Made& made, const Said& said, const std::string& unchanged);

    /**
     * Do a change to a material and record it, or say why there was none, as wear() does.
     **/
    Outcome alter(const command::Material::Made& made, const Said& said, const std::string& unchanged);

    /**
     * Record a modelling operation's change, or say why there was none. A modelling operation has
     * changed the mesh by the time it hands its record back.
     **/
    Outcome record(const command::Modelled& modelled, const Said& said);

    /**
     * Record an attribute operation's change, or say why there was none. The values are set by
     * the time it hands its record back, and none to record means the parts held them already.
     **/
    static Outcome record(command::Stack* history, const command::Assigned& assigned, const Said& said);

    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<command::Stack> history_;
    boost::shared_ptr<store::Project> project_;
    // milliseconds since the last autosave
    unsigned int sinceAutosave_;
};

};  // namespace v3d::editor::document
