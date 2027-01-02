/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <cstdint>

#include "Parts.h"
#include "Widgets.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

/**
 * The rows of an attachment of a figure's slot, whichever kind it is.
 **/
class AttachmentRows final {
 public:
    explicit AttachmentRows(const Parts& parts);

    /**
     * Draw an attachment's name, then what its kind has.
     *
     * A region and a point have a place, and a region a size. What shows an image has a colour, and
     * lists its images. A region and a mesh can be traced. A mesh says whether its image stays
     * under its points, and can be linked to in another slot. It lists its welds last. A clip has
     * its end slot and its side, and a path whether it is closed and how it is measured.
     *
     * @param attachment what the skin worn gives its slot under its name
     **/
    void draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::item::flat::Attachment& attachment);

 private:
    using Subject = command::figure::Change::Subject;

    /**
     * Draw what one kind has beside a colour and images.
     **/
    void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::Region& region) const;
    void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::Mesh& mesh) const;
    static void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::LinkedMesh& linked);
    void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::outline::Clipping& clip) const;
    static void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::outline::BoundingBox& box);
    void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::outline::Point& point) const;
    void shape(const Widgets& widgets, const Subject& subject, const scene::item::flat::outline::Path& path) const;

    /**
     * Draw the welds of a mesh, each with its distance and a button that takes it away. Under them
     * is a list of the figure's other meshes, which welds the mesh to the one picked.
     * @param id the mesh's id
     **/
    void welds(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject, std::int64_t id, const scene::item::flat::Mesh& mesh) const;

    /**
     * Draw where it stands on its joint and which way it is turned.
     **/
    template <typename Shape>
    void place(const Widgets& widgets, const Subject& subject, const Shape& shape) const;

    /**
     * Draw the layer of a painted file that a part is, or that the file has none for it. A list has
     * the layers of the file's other parts, of which the part takes the one picked. Its last entry
     * says that the layer is not this part.
     *
     * It draws nothing for a part that is no layer.
     *
     * @param part the part's id, in the file
     **/
    void layer(const Widgets& widgets, const Subject& subject, const scene::image::File& file, std::int64_t part) const;

    /**
     * Draw the images it shows, one to a row with the one shown at rest marked, and a missing layer
     * marked as one. A click on another shows that one. Under them are the layer and the file of
     * the one shown, and its pixels to a unit. Below are a button that reads a painted file again,
     * one that asks for other images, and for a region one that takes the size of its image.
     **/
    void images(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject, const scene::item::flat::Attachment& attachment) const;

    /**
     * Draw the settings of a trace, which are no change of the document, and the button that traces
     * the image shown at rest.
     **/
    void trace(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject) const;

    /**
     * The most that a drag sets the padding and the smallest island to, in pixels.
     **/
    static constexpr int MOST_PADDING = 64;
    static constexpr int MOST_SPECK = 4096;

    /**
     * How far apart the points added inside are, in the scene's units, when they are turned on.
     **/
    static constexpr float SPACING = 0.1F;

    /**
     * How far a pixel of drag moves the distance of a weld, which is a small share of a mesh.
     **/
    static constexpr float WELD_DRAG = 0.001F;

    Parts parts_;
    Edits edits_;
    shading::NameField name_;
};

};  // namespace v3d::editor::control::figure::properties
