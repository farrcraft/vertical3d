/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Accepted.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/Recorder.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/type/camera/Camera.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Visitor.h>

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Looks.h"
#include "Networks.h"
#include "Triangles.h"

namespace v3d::editor::render {

/**
 * Sends a scene to a RIB handler, one request at a time. A rib::Writer makes a RIB file of it,
 * and a renderer's handler renders it. Nothing reads a scene back from RIB.
 *
 * **The camera, the lights, and topology with a placement per mesh.** Each light is a
 * LightSource of RI's standard shader for its type, in world space. RI lights only what is
 * declared after a light, so every light is written before every mesh, whatever the scene's
 * order. The scene's cameras are not written as items: the caller passes the one the export
 * renders from. A scene with no light gets a distant light from the camera, shining the way it
 * looks, so that what it sees is lit.
 *
 * **The materials.** The materials the items and the figures wear are written as one MaterialX
 * document, in the file documentOf() names. The world begins with a block for each, whose Bxdf of
 * type "materialx" names the document and the material in it, and whose
 * `Attribute "moya" "string materialName"` names it as the scene does. A blended one has
 * `"int blend" [1]` in that attribute too. A dressed item lists the material of each slot in
 * `Attribute "moya" "string[n] materials"`, and its mesh gives each triangle its slot in a
 * "uniform int slot". Anything else is listed as having none. A list is written only where it
 * differs from the one in force.
 *
 * **The picture.** The render settings give the Format, the PixelSamples along each axis, and
 * the device moya renders on, as `Option "moya" "string device"` of `cpu` or `gpu`. No Hider is
 * written, since moya renders by path tracing alone. A Display names the file the
 * picture is written to, or a "framebuffer" display that leaves it in the renderer.
 *
 * **The hierarchy is kept.** Each item is an AttributeBegin block holding its local matrix and
 * an identifier of its name, and the blocks of the items beneath it nest inside. A light, which
 * is written at world level, has its identifier set there before it. A block is written only
 * when a mesh, a curve that renders or a part of a figure is inside it. A group or a joint with
 * none beneath it, a camera and a light therefore write none. A light's own LightSource is written
 * at world level from its world matrix, because RI turns off a light declared in a block when that
 * block ends.
 *
 * **A curve item renders only when its style says so.** Its curves are converted to basis
 * curves, and each run of curves with the same basis and wrap is one Curves request of that
 * many curves, after a Basis request when they are cubic. Each has the style's width as its
 * "constantwidth".
 *
 * **A mesh is one PointsPolygons**, as its deformers leave it. It holds every vertex of the mesh,
 * and the triangles each face is cut into, since RI draws a polygon only when it is flat and
 * convex. Its normals are a normal
 * N, its first UV attribute a float[2] st and its first colour a color Cs, as Triangles gives
 * them. A dressed item's mesh has no Cs, which would take the place of its materials' colours.
 * It has the attributes its materials read, each by the name layerPrimvar() gives it. Any other
 * mesh with no colour, and every curve, has a white Cs. Each is vertex where every corner at a
 * point holds the same value, and facevarying otherwise. A mesh whose faces are all flat has no
 * N, and RI lights each triangle by its own normal. Creases are not written, since RI reads
 * them only on a subdivision mesh.
 *
 * **A figure's block holds a block for each part it shows**, before those of its joints. A part's
 * identifier is the names of the figure and the slot, with a space between. Its points are in the
 * world, so `CoordSysTransform "world"` takes the place of the transformations around it. Its
 * `Attribute "moya"` lists its one material, and gives the figure's number, the part's place in the
 * draw order, and whether it is seen and lights nothing. Then it has one PointsPolygons with an st.
 *
 * **Geometry several items show is written once.** A shape that two or more items show, as
 * Looks has it, is an object. The block of the first item the walk meets that shows it holds an
 * ObjectBegin, the shape's PointsPolygons and an ObjectEnd, then an ObjectInstance. The block of
 * each later item that shows it holds an ObjectInstance alone. Objects are numbered from 1 in the
 * order they are written. A shape one item shows is written in that item's block.
 *
 * **A refusal ends the export.** The handler sees no request after the first it refuses, and
 * end() returns the refusal.
 **/
class RIBExportVisitor final : public scene::Visitor {
 public:
    /**
     * @param handler where the requests go, which outlives the export
     **/
    explicit RIBExportVisitor(v3d::rib::Handler* handler);

    /**
     * What a render of the export makes: its settings, and where its picture and its materials
     * go.
     **/
    struct Output {
        scene::RenderSettings settings;
        /** The file the picture is written to, or empty to keep it in the renderer. **/
        std::string file;
        /**
         * The MaterialX document the materials are written to, or empty for the picture's file
         * with the extension .mtlx.
         **/
        std::string materials;
        /**
         * The networks the MaterialX document holds already, which have every material the export
         * wears. Without them the export writes the document.
         **/
        boost::shared_ptr<const Networks> written{};
    };

    /**
     * The file an export's materials are written to, or empty when its output names none.
     **/
    static std::string documentOf(const Output& output);

    /**
     * The picture, the camera and the materials, sent before any mesh. A material that cannot be
     * written, or a document that cannot, ends the export as a refusal does.
     *
     * The caller passes the camera the export uses, a view's or one made from a scene
     * camera. Its frame aspect should be the picture's, or the picture is stretched.
     *
     * @param camera the view the scene is rendered from
     **/
    void begin(const v3d::type::camera::Camera& camera, const Output& output);

    /**
     * The screen window a camera is sent with: its ortho zoom by its pixel aspect for an
     * orthographic camera, and the pixel aspect by one for a perspective one.
     **/
    static v3d::rib::requests::ScreenWindow screen(const v3d::type::camera::Profile& profile);

    /** The name of the light a scene with no light of its own is given. **/
    static constexpr const char* CAMERA_LIGHT = "camera light";

    /** The colour of a surface that has no material and no colour of its own. **/
    static constexpr glm::vec3 UNPAINTED{ 1.0F };

    /** The name of the display a picture kept in the renderer is sent to. **/
    static constexpr const char* FRAMEBUFFER = "vertical3d";

    /**
     * Send the camera's light when the scene had none, then the meshes, and close the world
     * block. A render without this renders nothing.
     *
     * @return the first request the handler refused, and why
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> end();

    /**
     * One mesh: its block with its local matrix, then one PointsPolygons. It is held until
     * end(), so that it comes after every light.
     **/
    void visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shown) override;

    /**
     * A camera is not written. A light is written at once, as a LightSource with "from"
     * where it is and, for a distant or spot light, "to" one unit along its +z axis. A group,
     * a joint and a lattice have only their blocks. A figure has the parts figures() gave.
     **/
    void visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) override;
    void visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) override;
    void visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed, const scene::item::lattice::Cage& cage) override;

    /**
     * Close the item's block, if a mesh inside it opened it.
     **/
    void leave(const boost::shared_ptr<scene::item::Item>& item) override;

    /**
     * What the scene's items wear, and the shapes two or more of them show. Given before begin().
     * Without it, no item is dressed and each mesh is written in full.
     **/
    void looks(const Looks& looks);

    /**
     * The parts the scene's figures show, whose materials the looks have. Given before the scene is
     * visited. Without it, a figure is only a block.
     *
     * @param figures what made the surfaces, which outlives the export and is not asked for others
     *        before it ends
     **/
    void figures(const scene::figure::Rendered* figures, const scene::figure::Surfaces::Made& surfaces);

 private:
    /** The version of RIB the export is written in. **/
    static constexpr float RIB_VERSION = 3.03F;
    /** An identifier attribute that names what follows. **/
    static v3d::rib::ParameterList identifier(const std::string& name);
    static std::vector<float> floats(const glm::vec3& value);

    /**
     * The block of an item being visited: the name and local matrix that begin it, and
     * whether it has been sent.
     **/
    struct Block {
        std::string name;
        glm::mat4x4 local{ 1.0F };
        bool written = false;
        /** The materials in force in the block, by slot. **/
        std::vector<std::string> materials;
    };

    /**
     * Start an item's block, which is written once a mesh is found inside it.
     **/
    void enter(const std::string& name, const glm::mat4x4& local);

    /**
     * Write every block not yet written, outermost first, so a mesh can be written inside.
     **/
    void open();

    /**
     * Write the document the materials are in, unless the output has it written, and a block that
     * names each.
     **/
    void define(const Output& output);

    /**
     * List the materials of what the innermost block holds, by slot, unless they are in force.
     **/
    void wear(const std::vector<std::string>& materials);

    /** One part of a figure, in a block of its own. **/
    void part(const scene::figure::Surface& surface);

    /** A mesh's parameters: its points, and what a dressed one or any other has beside them. **/
    static v3d::rib::ParameterList parametersOf(const Triangles& cut, bool dressed);

    /** Keep the first refusal, and send every request after it nowhere. **/
    void send(const v3d::rib::Accepted& accepted);

    v3d::rib::Handler* handler_;
    /** Where the requests go after a refusal: a handler that takes each and does nothing. **/
    v3d::rib::Handler nobody_;
    std::optional<v3d::type::Failure> refused_;
    // the meshes, held until every light has been sent
    v3d::rib::Recorder body_;
    // the blocks of the item being visited and of each item above it, outermost first
    std::vector<Block> blocks_;
    unsigned int lights_ = 0;
    // where the camera is and the way it looks, for the light a scene with none is given
    glm::vec3 eye_{ 0.0F };
    glm::vec3 looks_{ 0.0F, 0.0F, 1.0F };
    Looks worn_;
    const scene::figure::Rendered* figures_ = nullptr;
    scene::figure::Surfaces::Made surfaces_;
    // the handle of each object written so far, by its shape
    std::map<Looks::Shape, std::string> objects_;
};

};  // namespace v3d::editor::render
