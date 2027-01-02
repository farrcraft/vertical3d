/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/constraint/ConstraintRows.h>
#include <vertical3d/src/control/deform/LatticeRows.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/deform/StackRows.h>
#include <vertical3d/src/control/figure/properties/Sections.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/control/rig/Sections.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control {

/**
 * The properties editor: an editor that shows the selected item's name, parent, placement and
 * settings, and edits them.
 *
 * It shows one item, when exactly one is selected, and otherwise says how many are. Each number
 * a curve can drive is shown as the current frame shows it, so a keyed number follows playback.
 * The rotation's order is a list beside its angles, and a choice from it gives the item that
 * order, keeping its angles, as one change. A camera adds its lens and projection, and a light
 * its emission and type. A curve item adds whether a render draws it, and its width. A mesh's
 * tab counts its vertices and faces, and says how many items share its geometry when others
 * show it too, with a button that gives the item a copy of its own. Below them it shows the
 * crease of the selected edges and vertices, and the colour of the selected vertices and faces,
 * each as the mean of the parts. A drag sets every selected part to the value shown, and is
 * one change when it ends. A new parent is a change of its own, which keeps the item where it
 * is in the world. A 2D joint adds its rest, its length and what it inherits, and a figure the
 * skin it wears and the pixels to a unit of its images. With a slot of a figure chosen on the item,
 * the slot and what it shows come first. A mesh adds its deformers, and a lattice its counts of
 * points, how it blends between them, and the offset of a selected point. A 3D joint adds its rest,
 * its length and its axis. A mesh adds its weight groups, the weights of its selected points
 * and the brush that paints them. Every item but a 2D joint adds the constraints that pose it and
 * those that follow it.
 *
 * An edit is written into the item as it happens, so the views follow a drag of a number. When
 * the edit ends, or its item stops being the one shown, it is recorded in the history as one
 * change, which undo takes back whole. While auto key is on, the numbers it changed are keyed at
 * the current frame in the same change. Otherwise an edit to a keyed number is pending until the
 * frame is set, as a manipulator's is. A lens, an emission or a style an edit would make invalid
 * is not written.
 **/
class PropertiesEditor final : public Panel {
 public:
    /**
     * The kind of a properties editor.
     **/
    static constexpr std::string_view KIND = "properties";

    /**
     * What a number is called in the editor, and how far a drag of one pixel moves it.
     **/
    struct Field final {
        std::string group;   /**< the heading it is shown under, such as "Translation" **/
        std::string label;   /**< what it is called under the heading, such as "X" **/
        float speed = 0.0F;
    };

    /**
     * @return how a property path is shown and dragged
     **/
    static Field field(const std::string& path);

    /**
     * @return how a property path of one item is shown and dragged. A number of a deformer is
     *         grouped under the deformer's name, and one of a lattice's point under the point's
     *         number. One of a constraint along an axis is grouped with those along the others, and
     *         any other under "Constraint"
     **/
    static Field field(const scene::item::Item& item, const std::string& path);

    /**
     * What an operation on the document did, for the editor to log and show.
     **/
    using Report = std::function<void(const document::Outcome& outcome)>;

    /**
     * @param document what is shown and changed. An edit of a value is recorded in its history
     *        when it ends, and a change of a parent, of what renders or of the unit is one of
     *        its operations
     * @param report what is told what an operation did
     **/
    PropertiesEditor(const boost::shared_ptr<document::Document>& document, const Report& report);

    /**
     * Share which slots of figures are chosen. Without it the editor shows no slot.
     **/
    void slots(const boost::shared_ptr<selection::ChosenSlots>& slots);

    /**
     * Give what runs a command by its name, for a button that asks for files.
     **/
    void commands(const std::function<void(const std::string& command)>& run);

    /**
     * Share which weights the views show, whose group is the one chosen here, and the brush that
     * paints them. Without them the editor has a choice of its own, and shows no brush and no lock.
     **/
    void weights(const boost::shared_ptr<view::weight::Shown>& shown, const boost::shared_ptr<tool::WeightBrush>& brush);

    /**
     * Share how a figure's meshes are traced and edited. Without it the editor has settings of its
     * own.
     **/
    void meshes(const boost::shared_ptr<tool::MeshSettings>& settings);

    /**
     * Resolve the icons of the deformers' and the constraints' rows and the locks of the weight
     * groups through this. Without it none shows an icon, no deformer or constraint can be switched
     * and no group locked.
     **/
    void icons(const deform::StackRows::Icons& resolve);

    /**
     * @return what a property path's value is shown with. A distance takes the scene's unit of
     *         length, a lens's angle or a rotation a degree sign, and a light's cone "rad". A
     *         scale, an intensity or a colour takes nothing
     **/
    static std::string unit(const std::string& path, scene::Length length);

    /**
     * Draw one properties editor into a region of the window, and write and record what it
     * edits.
     *
     * With nothing selected it shows the scene's own settings: its unit of length. With one
     * item selected it shows tabs. Item holds every number and setting the item has, under
     * headings that each fold. Slot, and one of the kind of what the slot shows, are there while a
     * slot is chosen. Transform holds the item's placement and its rotation order. The kind's name
     * holds what a camera, a light, a curve or a figure has of its own, and Rest what a joint of
     * either kind has. Deformers holds what bends a mesh. Item holds its name, its parent and
     * whether it is shown in renders. Constraints holds what makes the item follow others, and what
     * follows it. Mesh, for a mesh, counts its vertices and faces and
     * has its weight groups. Keys lists the item's curves. A group of numbers along x, y and z is
     * one row of three, each led by its axis's letter and edged on its left in the axis's colour.
     * Each editor keeps its own folds while the editor runs.
     *
     * @param editor the editor's id, which keeps its widgets apart from another's
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region);

    /**
     * Draw one properties editor into the region its area gives it.
     **/
    void draw(const Drawn& drawn) override;

    /**
     * Drop which headings an editor has folded, and record the change under way in it.
     **/
    void forget(std::size_t editor) override;

 private:
    /**
     * How far a pixel of drag moves a number with no speed of its own, and a curve item's width.
     **/
    static constexpr float DEFAULT_SPEED = 0.01F;
    static constexpr float WIDTH_SPEED = 0.001F;

    /**
     * How far a pixel of drag moves a crease's sharpness, and a channel of a colour.
     **/
    static constexpr float CREASE_SPEED = 0.01F;
    static constexpr float COLOUR_SPEED = 0.005F;

    /**
     * How each property path is shown, and how far a pixel of drag moves it. A placement moves a
     * hundredth of a unit, and an angle half a degree.
     **/
    static const std::map<std::string, Field>& fields();

    /**
     * @return whether values can be written into an item: its pose is one it can hold, and so is
     *         the style of a curve item
     **/
    static bool valid(const scene::item::Item& item, const command::Edit::Values& values);

    /**
     * An edit that has begun and not ended: the item, its values when it began, and how many
     * times the history had been cleared then.
     **/
    struct Pending final {
        boost::shared_ptr<scene::Scene> scene;  /**< the scene the item is in, where auto key sets its key **/
        boost::shared_ptr<scene::item::Item> item;
        command::Edit::Values before;
        std::string what;   /**< the name of the change, such as "rename" **/
        std::size_t clears = 0;
    };

    /**
     * @return what the rows of deformers and of a lattice act on
     **/
    deform::Parts deforming();

    /**
     * An item's numbers as the current frame shows them.
     **/
    struct Seen final {
        scene::Pose pose;
        std::map<std::string, float> values;    /**< by their paths, with the rotation's angles closest to those last shown **/
        scene::Length length = scene::Length::Metre;
    };

    /**
     * Read an item's numbers from the current frame, and keep its angles for the next.
     **/
    Seen see(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Draw the Item tab: the item's placement, what its kind has of its own, and its name and
     * parent, each under a heading.
     **/
    void itemTab(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Draw a heading that folds, kept folded or open for the editor being drawn.
     *
     * @return whether to draw what is under it
     **/
    bool heading(v3d::ui::Immediate* ui, const std::string& title);

    /**
     * @return the numbers of another item than the one shown, as the current frame shows them
     **/
    static Seen other(const scene::Scene& scene, const scene::item::Item& item);

    /**
     * @return whether an edit of an item's numbers can be under way while another is shown: it is
     *         that item, or it holds the numbers of a constraint shown for it
     **/
    static bool edits(const scene::Scene& scene, const scene::item::Item& shown, const scene::item::Item& edited);

    /**
     * Draw the item's name, the combo of what it can go beneath and whether it is shown in
     * renders, and write and record a change to any of them.
     **/
    void itemSettings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Draw numbers a curve can drive, and write what is dragged or typed.
     *
     * @param paths the property paths to draw, in order. Consecutive paths of one group are drawn
     *        under its name. A deformer's are drawn with no name, since its row has it, and so are
     *        those of a constraint that are not along an axis
     **/
    void numbers(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Seen& seen, const std::vector<std::string>& paths);

    /**
     * Draw one number, and write it into the item when it is dragged or typed.
     **/
    void number(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Seen& seen, const std::string& path,
        const v3d::ui::Immediate::NumberLook& look);

    /**
     * Draw the list of rotation orders, with the item's chosen. A choice gives the item that
     * order as one of the document's operations, which keeps its angles.
     **/
    void order(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Draw the scene's own settings, and record a change to them.
     **/
    void sceneSettings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::Scene>& scene);

    /**
     * Draw a mesh's counts of vertices and faces, and how many items share its geometry when
     * others show it too. Its button gives the item a copy of its own.
     **/
    void meshCounts(v3d::ui::Immediate* ui, const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Draw the crease and the colour of a mesh item's selected parts, under a line that counts
     * them: an edge's crease, a vertex's crease and colour, and a face's colour.
     **/
    void meshAttributes(v3d::ui::Immediate* ui, const scene::Scene& scene, const scene::item::Mesh& item);

    /**
     * Draw one number of the selected parts' attributes, and write it into them when it is
     * dragged or typed.
     *
     * @param named its label and how far a pixel of drag moves it
     * @param what the name of the change, such as "crease"
     * @param write sets every selected part to the value
     **/
    void attributeNumber(v3d::ui::Immediate* ui, const boost::shared_ptr<v3d::brep::BRep>& mesh, const Field& named, float value,
        const std::string& what, const std::function<void(float value)>& write);

    /**
     * Draw each curve an item has: the property it drives and how many keys it holds.
     **/
    static void keys(v3d::ui::Immediate* ui, const scene::Scene& scene, const scene::item::Item& item);

    /**
     * Draw what a kind adds that is not a number: a camera's projection, a light's type, and a
     * curve item's style.
     **/
    void settings(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item);

    /**
     * Remember an item's values before the first change of an edit, and what the change is
     * called. An edit of another item that has not ended is recorded first.
     **/
    void begin(const boost::shared_ptr<scene::item::Item>& item, const std::string& what);

    /**
     * Record the edit that has ended, if it changed anything. An edit begun before the history
     * was cleared, as opening a project clears it, was made to the scene that was replaced, and
     * is dropped.
     **/
    void finish();

    /**
     * An edit of the attributes of a mesh's selected parts that has begun and not ended: the
     * mesh, its attributes when it began, and how many times the history had been cleared then.
     **/
    struct PendingAttributes final {
        boost::shared_ptr<v3d::brep::BRep> mesh;
        v3d::brep::Attributes before;
        std::string what;
        std::size_t clears = 0;
    };

    /**
     * Remember a mesh's attributes before the first change of an edit of them. An edit of
     * another mesh that has not ended is recorded first.
     **/
    void beginAttributes(const boost::shared_ptr<v3d::brep::BRep>& mesh, const std::string& what);

    /**
     * Record the edit of attributes that has ended, if it changed anything, as finish() records
     * an edit of an item.
     **/
    void finishAttributes();

    /**
     * Run an operation the editor asked the document for, and report what it did.
     **/
    void run(const document::Outcome& outcome) const;

    boost::shared_ptr<document::Document> document_;
    Report report_;
    boost::shared_ptr<command::Stack> history_;
    // the scene last drawn, which a new edit is made in
    boost::shared_ptr<scene::Scene> scene_;
    std::optional<Pending> pending_;
    std::optional<PendingAttributes> painting_;
    // the rows of a mesh's deformers, and of a lattice
    deform::StackRows stack_;
    deform::LatticeRows lattice_;
    // the rows of what joins the item to others
    constraint::ConstraintRows constraints_;
    // the rows of a 3D joint, and of a mesh's weights
    rig::Sections rig_;
    // the rows of a figure, of a 2D joint, and of the slot chosen on one
    figure::properties::Sections sections_;
    // the item the angles were last shown for, and the angles
    boost::shared_ptr<scene::item::Item> turned_;
    glm::vec3 angles_{ 0.0F };
    // the editor being drawn, and the headings each editor has folded
    std::size_t editor_ = 0;
    std::map<std::size_t, std::set<std::string>> folded_;
};

};  // namespace v3d::editor::control
