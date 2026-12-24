/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/shape/ShapeWriter.h>
#include <api/interchange/usd/internal/skel/Motion.h>
#include <api/interchange/usd/internal/skel/Rigs.h>
#include <api/interchange/usd/internal/skel/SkelWriter.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdGeom/curves.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/xformable.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Bindings.h"
#include "Looks.h"
#include "Primvars.h"
#include "Textures.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

/**
 * Fills a stage in memory from a scene, as usd::write() describes. A writer runs once.
 **/
class Writer final {
 public:
    /**
     * @param metresPerUnit how many metres the stage's unit of length is
     * @param textures where the images of the materials go, which the caller finishes
     **/
    Writer(const Scene& scene, double metresPerUnit, const MaterialTools& tools, Textures* textures);

    /**
     * @return the stage, held in memory, for the caller to save
     **/
    pxr::UsdStageRefPtr run();

    /**
     * @return what the scene held that the stage cannot, one line each
     **/
    const std::vector<std::string>& notes() const;

 private:
    /**
     * A camera's vertical aperture, in tenths of the stage's unit. Its focal length is set from
     * it, so only the ratio of the two holds the angle of view.
     **/
    static constexpr double APERTURE = 24.0;
    /**
     * A camera's apertures are in tenths of the stage's unit.
     **/
    static constexpr double APERTURE_UNIT = 0.1;
    /**
     * The width over the height of a picture whose camera does not say, which is 35 mm film's.
     **/
    static constexpr double FILM_ASPECT = 1.5;
    /**
     * USD's frame rate when the scene gives none.
     **/
    static constexpr double DEFAULT_RATE = 24.0;
    /**
     * A sphere light's intensity, times pi, is the watts it gives out. Spread over a whole
     * sphere of directions, that is a quarter of its intensity in watts per steradian.
     **/
    static constexpr float SPHERE_RADIANCE = 4.0F;

    /**
     * How a BasisCurves prim's points make its curves.
     **/
    struct Form {
        pxr::TfToken type;
        pxr::TfToken basis;
        pxr::TfToken wrap;

        bool operator<(const Form& other) const;
    };

    /**
     * How many points a cubic Bezier curve's BasisCurves prim holds for each point on the curve.
     **/
    static constexpr std::size_t BEZIER_STEP = 3;
    /**
     * The most frames a timeline samples keys on, eleven and a half hours at 24 frames a second.
     **/
    static constexpr std::uint32_t MOST_FRAMES = 1000000;

    /**
     * The curves of a node that one prim holds: a BasisCurves prim of one form, or a
     * NurbsCurves prim.
     **/
    struct CurveGroup {
        std::optional<Form> form;
        std::vector<std::size_t> curves;
    };

    /**
     * A name for a prim beneath a parent that no other child of it has, made by adding _1, _2
     * and so on.
     **/
    std::string childName(const pxr::SdfPath& parent, const std::string& name, std::string_view fallback);
    /**
     * Each frame of the timeline, as a time code.
     **/
    std::vector<double> frames() const;
    /**
     * The times of the first and last key of every kind the scene has, or nothing when nothing is
     * keyed.
     **/
    std::optional<std::pair<float, float>> keyedSpan() const;
    /**
     * Set the stage's axes, unit and timeline.
     **/
    void addMetadata();
    /**
     * Write each mesh more than one node holds once, beneath the abstract prim Prototypes.
     **/
    void addPrototypes();
    /**
     * Write the skeletons of a rig, at the first of its joints.
     **/
    void addSkeletons(std::size_t rig);
    /**
     * Write each of the scene's materials beneath the root's mtl scope.
     **/
    void addMaterials();
    /**
     * Which of a mesh, a camera, a light and curves a node holds, and its curves' groups.
     **/
    struct Contents {
        bool mesh = false;
        bool camera = false;
        bool light = false;
        bool curves = false;
        std::vector<CurveGroup> groups;
    };

    Contents contentsOf(std::size_t index);
    void addNode(std::size_t index);
    /**
     * Write the first of a node's contents that its own prim can hold into it.
     *
     * @return whether the prim holds it
     **/
    bool addOwn(const pxr::SdfPath& path, std::size_t index, const Contents& contents);
    /**
     * Write each of a node's contents its prim does not hold as a marked child, and note each
     * that reads back as a node of its own.
     **/
    void addHeld(const pxr::SdfPath& path, std::size_t index, const Contents& contents, bool holds);
    /**
     * Note each lens or emission channel on a node that has no camera or light for it.
     **/
    void noteMissingKeys(std::size_t index, const Contents& contents);
    /**
     * Mark a prim as holding its parent's mesh, camera, light or curves.
     **/
    static void markHolder(const pxr::UsdPrim& prim);
    /**
     * Write a node's placement as a translate, the rotate of its order, and a scale, each sampled
     * on every frame when the node's channels key it.
     **/
    void place(const pxr::UsdGeomXformable& xformable, std::size_t node);
    /**
     * Set a node's visibility and purpose.
     **/
    static void show(const pxr::UsdPrim& prim, const Node& node);
    /**
     * Write a node's mesh at a path, or a reference to its prototype when it is shared. A mesh
     * that wears a skin is never shared. Any other mesh with blend shapes is beneath a
     * skeleton's root at the path.
     **/
    void addMeshPrim(const pxr::SdfPath& path, std::size_t node, bool holder);
    /**
     * Write a mesh with blend shapes and the skeleton they need beneath a skeleton's root.
     *
     * @param prototype the root's path when it is a prototype, or an empty path
     **/
    void addBlended(const pxr::SdfPath& root, const Mesh& mesh, const pxr::SdfPath& prototype);
    /**
     * @param targets the name an animation plays each target by, or nothing for the targets' own
     **/
    void fillMesh(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const std::vector<std::string>& targets = {});
    /**
     * Write each of a mesh's UV sets, colours and other attributes as a primvar.
     **/
    void addPrimvars(const pxr::UsdGeomMesh& prim, const Mesh& mesh);
    /**
     * Write the first colour as displayColor, with displayOpacity where any is not opaque, and
     * each other colour as a primvar of its name.
     **/
    void addColours(const pxr::UsdGeomPrimvarsAPI& primvars, const Mesh& mesh, const Primvars& names);
    /**
     * Write each of a mesh's other attributes as a primvar of its type.
     **/
    void addOthers(const pxr::UsdGeomPrimvarsAPI& primvars, const Mesh& mesh, const Primvars& names);
    static void addCreases(const pxr::UsdGeomMesh& prim, const Mesh& mesh);
    /**
     * Write an attribute as a primvar of a type, its values converted by convert. One on the
     * corners is indexed, so each different value is stored once.
     **/
    template <typename T, typename Usd, typename Convert>
    void addPrimvar(const pxr::UsdGeomPrimvarsAPI& primvars, const std::string& name, const mesh::Attribute<T>& attribute,
        const pxr::SdfValueTypeName& type, Convert convert);
    /**
     * Whether an attribute holds one value for each part of its domain. One that does not is
     * noted.
     **/
    template <typename T>
    bool fits(const Mesh& mesh, const mesh::Attribute<T>& attribute);
    void addCamera(const pxr::SdfPath& path, std::size_t camera, std::size_t node);
    void addLight(const pxr::SdfPath& path, std::size_t light, std::size_t node);
    /**
     * Sort a node's curves into the groups one prim each can hold, and note each curve USD
     * cannot hold.
     **/
    std::vector<CurveGroup> groupsOf(const Curves& curves);
    /**
     * Write a group of curves as a BasisCurves prim of its form, or a NurbsCurves prim.
     **/
    void addCurvesPrim(const pxr::SdfPath& path, const Curves& curves, const CurveGroup& group);
    /**
     * The points a BasisCurves prim holds for a curve: its own points, or a Bezier curve's
     * points on the curve with the handles between them.
     **/
    static std::vector<glm::vec3> basisPointsOf(const v3d::curve::Curve& curve);
    /**
     * Write a group of open NURBS curves as a NurbsCurves prim, with clamped uniform knots for
     * a curve that has none.
     **/
    void addNurbsPrim(const pxr::SdfPath& path, const Curves& curves, const CurveGroup& group);
    /**
     * Set a curves prim's points, counts, constant width when it has one, and extent.
     **/
    static void finishCurves(pxr::UsdGeomCurves prim, const pxr::VtVec3fArray& points, const pxr::VtIntArray& counts, float width);
    Scene scene_;
    Looks looks_;
    Bindings bindings_;
    double metres_;
    double rate_;
    double startCode_;
    double endCode_;
    /**
     * How many frames the timeline runs past its first.
     **/
    std::uint32_t steps_ = 0;
    pxr::UsdStageRefPtr stage_;
    std::vector<std::string> notes_;
    shape::ShapeWriter shapes_;
    skel::Motion motion_;
    skel::Rigs rigs_;
    skel::SkelWriter skeletons_;
    /**
     * The path of each node written, which is empty for a joint that has no prim.
     **/
    std::vector<pxr::SdfPath> paths_;
    /**
     * How many nodes hold each mesh without a skin.
     **/
    std::vector<std::size_t> users_;
    std::vector<pxr::SdfPath> prototypes_;
    std::vector<bool> parents_;
    std::unordered_map<pxr::SdfPath, std::set<std::string>, pxr::SdfPath::Hash> taken_;
};

};  // namespace v3d::interchange::usd::internal
