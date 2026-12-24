/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/basisCurves.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdGeom/curves.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/nurbsCurves.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdLux/sphereLight.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Materials.h"

namespace v3d::interchange::usd::internal {

/**
 * Fills a scene from a stage, as usd::read() describes. A reader reads one stage once.
 **/
class Reader final {
 public:
    explicit Reader(const pxr::UsdStageRefPtr& stage);

    /**
     * @param materialx the directory of MaterialX's standard libraries
     **/
    Imported read(const boost::filesystem::path& materialx);

 private:
    /**
     * A camera's apertures are in tenths of the stage's unit.
     **/
    static constexpr double APERTURE_UNIT = 0.1;
    /**
     * A shaping cone of a quarter turn or more lights the whole half space in front of it. A
     * sphere light with no shaping lights that side the same way, so only a narrower cone is a
     * spot.
     **/
    static constexpr float WIDEST_SPOT = 90.0F;
    /**
     * The solid angle of a whole sphere, which is also its surface over the square of its radius.
     **/
    static constexpr float SPHERE = 4.0F * glm::pi<float>();
    /**
     * The sharpness of an infinitely sharp crease, as OpenSubdiv takes it.
     **/
    static constexpr float SHARPEST = 10.0F;
    /**
     * The primvars USD's tools take as a mesh's first UV set and first colour.
     **/
    static constexpr std::string_view FIRST_UV = "st";
    static constexpr std::string_view FIRST_COLOR = "displayColor";
    /**
     * The primvar that holds the alpha of displayColor.
     **/
    static constexpr std::string_view OPACITY = "displayOpacity";

    /**
     * A GfMatrix4d is row major and turns a row vector, so its rows are glm's columns, and the
     * elements copy across in place.
     **/
    static glm::mat4 toGlm(const pxr::GfMatrix4d& matrix);
    /**
     * A run of count points from first.
     **/
    static std::vector<glm::vec3> toGlm(const pxr::VtArray<pxr::GfVec3f>& points, std::size_t first, std::size_t count);
    /**
     * An attribute's value at a time, or a fallback when it has none there.
     **/
    template <typename T>
    static T valueOf(const pxr::UsdAttribute& attribute, pxr::UsdTimeCode time, const T& fallback);
    /**
     * The same values in every key, which leave a part of a placement unkeyed.
     **/
    static bool constant(const std::vector<glm::vec4>& values);
    /**
     * @param resets set to whether the prim discards its parent's placement
     **/
    static glm::mat4 localAt(const pxr::UsdGeomXformable& xformable, pxr::UsdTimeCode time, bool* resets);
    /**
     * A left handed mesh runs clockwise seen from outside, so each face is turned round, and
     * the values of its corners with it.
     **/
    static void reverseFaces(Mesh* mesh);
    /**
     * Turn round each face's run of values, as counts gives the runs.
     **/
    template <typename T>
    static void reverseRuns(const std::vector<std::uint32_t>& counts, std::vector<T>* values);
    /**
     * @return how many parts of a domain a mesh has
     **/
    static std::size_t partsOf(const Mesh& mesh, mesh::Domain domain);
    /**
     * @return the domain of a primvar's interpolation, or nothing for one USD does not define
     **/
    static std::optional<mesh::Domain> domainOf(const pxr::TfToken& interpolation);
    /**
     * Put a mesh's UV sets and colours in order: st and displayColor first, as UsdPreviewSurface
     * and the viewers read them, then the rest by name, as the stage gives them.
     **/
    static void orderSets(Mesh* mesh);

    /**
     * Read where a prim is shown into its node. An invisible prim is neither seen nor rendered,
     * and a guide or a proxy is seen and not rendered.
     **/
    void shownOf(const pxr::UsdPrim& prim, Node* node) const;

    /**
     * Whether a prim has no transform operations of its own and keeps its parent's placement.
     **/
    static bool placesNothing(const pxr::UsdPrim& prim);
    /**
     * Whether a prim is invisible, a guide or a proxy.
     **/
    bool hidden(const pxr::UsdPrim& prim) const;
    /**
     * Whether a prim is a root an exporter made to hold the scene, which places nothing and
     * is marked as GENERATED says.
     **/
    static bool generatedRoot(const pxr::UsdPrim& prim);
    /**
     * Whether a prim is a mesh, a camera, a light or curves.
     **/
    static bool holdsContent(const pxr::UsdPrim& prim);
    /**
     * How many children a prim has, an instance's included.
     **/
    static std::size_t childrenOf(const pxr::UsdPrim& prim);
    /**
     * The prim whose mesh, camera, light or curves a prim carries: the prim itself, or the one
     * child of an instance when that child places nothing and is shown. Nothing when the prim
     * carries none.
     **/
    std::optional<pxr::UsdPrim> contentOf(const pxr::UsdPrim& prim) const;
    /**
     * The node of a prim's parent, when the prim is read as part of it.
     *
     * A prim is part of its parent when it places nothing, is shown, and either is marked as
     * HOLDS_PARENT says or is its parent's only child, as Blender writes an object's data. The
     * parent is an Xform whose node carries nothing yet, or, for marked curves, carries only
     * curves, which the prim's curves join.
     **/
    std::optional<std::size_t> holderOf(const pxr::UsdPrim& prim, const pxr::UsdPrim& content) const;
    /**
     * The order of the first rotate operation that turns about all three axes, or nothing when
     * there is none.
     **/
    static std::optional<Node::Order> orderOf(const pxr::UsdGeomXformable& xformable);
    /**
     * Read a prim as a node, or as part of its parent's.
     *
     * @return whether its children are read already, through an instance
     **/
    bool addPrim(const pxr::UsdPrim& prim);
    /**
     * Give a node the mesh, camera, light or curves of a prim, with their keys.
     **/
    void addContent(const pxr::UsdPrim& content, std::size_t node);
    /**
     * The group that turns a keyed prim at the top of a z up stage, made when one is first met.
     **/
    std::size_t stageNode();
    std::size_t addMesh(const pxr::UsdGeomMesh& source, const std::string& name);
    /**
     * The mesh of a prim, read once for every instance of its prototype whose materials are the
     * same. An instance that binds others has a copy of the mesh with its own slots.
     **/
    std::size_t meshOf(const pxr::UsdPrim& content, const std::string& name);
    /**
     * Whether a prim is a scope that holds materials and nothing else, which makes no group.
     **/
    static bool holdsMaterials(const pxr::UsdPrim& prim);
    /**
     * Read a mesh's normals, UV sets and colours. The normals primvar is read where it is
     * authored, and the normals attribute otherwise, as USD's own readers do. Each texCoord2f
     * primvar is a UV set, and each color3f or color4f primvar a colour, a color3f one opaque.
     * Any other primvar, one with more than one value for each part, and one whose values do not
     * match its parts, is left out with a note.
     **/
    void addPrimvars(const pxr::UsdGeomMesh& source, Mesh* mesh);
    /**
     * A primvar's values, with its indices applied, as an attribute on the domain of its
     * interpolation.
     *
     * @return the attribute, or nothing when the primvar holds no values of Usd, or, with a
     *         note, when there is not one value for each part of the domain
     **/
    template <typename T, typename Usd, typename Convert>
    std::optional<mesh::Attribute<T>> primvarOf(const pxr::UsdGeomPrimvar& primvar, const Mesh& mesh, Convert convert);
    /**
     * Add an attribute to a list of sets, when there is one.
     **/
    template <typename T, typename Set>
    static void keep(std::optional<mesh::Attribute<T>> attribute, std::vector<Set>* sets);
    /**
     * Read a primvar of flags, whole numbers, or one to four floats among a mesh's others.
     *
     * @return whether the primvar is of such a type
     **/
    bool addOther(const pxr::UsdGeomPrimvar& primvar, Mesh* mesh);
    /**
     * @return a sharpness clamped to the range from 0 to 10
     **/
    static float sharpnessOf(float sharpness);
    /**
     * @return whether a point index from the file names one of a mesh's points
     **/
    static bool hasPoint(const Mesh& mesh, int index);
    /**
     * Read a mesh's creases along edges, each sharpness clamped to 10. Creases whose points or
     * sharpnesses do not match them are left out with a note, and so is an edge that names a
     * point the mesh does not have.
     **/
    void addCreases(const pxr::UsdGeomMesh& source, Mesh* mesh);
    /**
     * Read a mesh's creases at points, each sharpness clamped to 10. Corners whose sharpnesses
     * do not match them are left out with a note, and so is one at a point the mesh does not
     * have.
     **/
    void addPointCreases(const pxr::UsdGeomMesh& source, Mesh* mesh);
    /**
     * Values as an attribute on a domain, each made by convert.
     *
     * @return the attribute, or nothing, with a note, when there is not one value for each
     *         part of the domain
     **/
    template <typename T, typename Usd, typename Convert>
    std::optional<mesh::Attribute<T>> attributeOf(const std::string& name, const pxr::VtArray<Usd>& values, const pxr::TfToken& interpolation,
        const Mesh& mesh, Convert convert);
    /**
     * The curves of a BasisCurves prim. A cubic basis other than Bezier, B-spline and Catmull-Rom
     * is noted and its prim made a group. A curve its type, basis and wrap make nothing of is
     * left out, and noted.
     **/
    std::optional<std::size_t> addBasisCurves(const pxr::UsdGeomBasisCurves& source, const std::string& name);
    /**
     * The curves of a NurbsCurves prim. Each takes its order, its run of the knots and, when the
     * prim has them, its points' weights.
     **/
    std::optional<std::size_t> addNurbsCurves(const pxr::UsdGeomNurbsCurves& source, const std::string& name);
    /**
     * The curves of a Curves prim, each made from its run of the points by make, and their
     * width, the mean of the prim's widths. A curve make gives nothing for, or one
     * curve::validate() refuses, is left out.
     *
     * @return the curves' index in the scene, or nothing when the prim gave no curve
     **/
    template <typename Make>
    std::optional<std::size_t> addCurves(const pxr::UsdGeomCurves& source, const std::string& name, Make make);
    /**
     * A camera's lens at a time, without its name. A far plane infinitely far away is none.
     **/
    static Camera cameraAt(const pxr::UsdGeomCamera& source, pxr::UsdTimeCode time);
    std::size_t addCamera(const pxr::UsdGeomCamera& source, const std::string& name);
    /**
     * A light's emission at a time, without its name, or nothing for a light the scene cannot
     * hold.
     **/
    std::optional<Light> lightAt(const pxr::UsdPrim& prim, pxr::UsdTimeCode time) const;
    std::optional<std::size_t> addLight(const pxr::UsdPrim& prim, const std::string& name);
    /**
     * A sphere's power is its radiance times pi times its surface, or times pi alone when it is
     * normalized or has no size. Spread over a sphere of directions, that is watts per steradian.
     **/
    float sphereIntensity(const pxr::UsdLuxSphereLight& sphere, float radiance, bool normalized, pxr::UsdTimeCode time) const;
    static void shape(const pxr::UsdPrim& prim, pxr::UsdTimeCode time, Light* light);
    /**
     * Every time any of the attributes is sampled at, rising.
     **/
    static std::vector<double> timesOf(const std::vector<pxr::UsdAttribute>& attributes);
    /**
     * Add a channel of a node to the scene, unless it keeps one value.
     **/
    void keepChannel(Channel channel, std::size_t node);
    /**
     * A camera's keyed lens, read at each time the stage samples it, as linear keys of its angle
     * of view or its extent, and of its clipping distances.
     **/
    void addLensKeys(const pxr::UsdGeomCamera& source, std::size_t node);
    /**
     * A light's keyed emission, read at each time the stage samples it, as linear keys of its
     * colour, its intensity and its cone.
     **/
    void addEmissionKeys(const pxr::UsdPrim& prim, std::size_t node);
    /**
     * A keyed placement, read at every time the stage samples it. A rotation keeps to the same
     * side as the key before, so linear keys turn the short way.
     **/
    void addKeys(const pxr::UsdGeomXformable& xformable, std::size_t node);

    pxr::UsdStageRefPtr stage_;
    pxr::UsdTimeCode rest_;
    double perSecond_;
    double metres_;
    glm::mat4 upright_;
    Materials materials_;
    Scene scene_;
    std::vector<std::string> notes_;
    std::unordered_map<pxr::SdfPath, std::size_t, pxr::SdfPath::Hash> nodes_;
    /**
     * The scene's meshes for each Mesh prim read, an instance's by the prim in its prototype. There
     * is one for each way the instances bind materials.
     **/
    std::unordered_map<pxr::SdfPath, std::vector<std::size_t>, pxr::SdfPath::Hash> meshes_;
    std::optional<std::size_t> stageGroup_;
};

};  // namespace v3d::interchange::usd::internal
