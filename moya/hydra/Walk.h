/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "prim/Camera.h"
#include "Observer.h"
#include "prim/Settings.h"
#include "prim/Shape.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra {

/**
 * Walks the scene index's prims into the scene, by the notices the observer gathered.
 *
 * **It keeps each prim's object by the prim's path**, which is the object's name, so that a notice
 * finds it. A prim added again is read again, a prim dirtied is read whole, and a subtree removed
 * removes every object under it.
 *
 * **It reads cameras, geometry, render settings prims and the scene globals.** A `camera` prim is
 * a camera. A geometry prim, as `Shape` reads one, is its geometry with an `instance` that
 * places it. The root prim's scene globals name the active settings prim, the primary camera and
 * the current frame. The options look through the primary camera, or else the one the active
 * settings prim names. Their frame is the current frame, rounded.
 *
 * **The active settings prim's `moya:` settings are options parameters** of the same name, such
 * as `moya:samples`. A setting the options do not declare, or of a type they do not hold, is
 * logged and changes nothing. A setting no longer given goes back to its fallback. The resolution,
 * the pixel aspect, the crop, the camera and the frame are the pass's and the scene globals', and
 * no setting gives them.
 *
 * **A geometry prim is placed by an instance of the same name** while it is visible, of a purpose
 * the active settings prim includes, and placed by no instancer. The instance holds its flattened
 * transform and whether it is double-sided, and places the prim's one object or its group. A
 * prim whose parts or kinds change, or that loses a primvar, is made again, since the scene
 * cannot take a primvar back. A parameter a prim no longer gives goes back to its fallback.
 *
 * **A parameter is set only when its value changed**, so a prim read again with nothing new edits
 * nothing.
 **/
class Walk final {
 public:
    /**
     * What a render pass frames: the options' resolution, crop window and pixel aspect, and the
     * policy that makes an aperture the frame's aspect, when the host gives one.
     **/
    struct Framing {
        glm::ivec2 resolution { 0 };
        glm::vec4 crop { 0.0F, 1.0F, 0.0F, 1.0F };
        float pixelAspect { 1.0F };
        std::optional<PXR_NS::CameraUtilConformWindowPolicy> policy;

        bool operator==(const Framing & other) const = default;
    };

    /** A walk into a scene, which makes the options there. **/
    Walk(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger);

    /** Reads what the notices name from the scene index, and edits the scene. Whether it did. **/
    bool take(const std::vector<Observer::Notice> & notices, const PXR_NS::HdSceneIndexBaseRefPtr & index);

    /** Gives the options a pass's framing, and conforms the cameras to it. Whether it edited. **/
    bool frame(const Framing & framing);

    /** Sets the options' resolution again, so that a commit makes a version with no change. **/
    void touch();

 private:
    /** A camera prim the walk read, its object, and the parameters it last set there. **/
    struct Held {
        scene::Handle handle;
        prim::Camera camera;
        std::map<std::string, scene::Value> set;
    };

    /**
     * One object of a geometry prim's: its kind, what the walk last set on it and declared there,
     * and in a group, the instance that places it there.
     **/
    struct Made {
        std::string kind;
        scene::Handle geometry;
        std::map<std::string, scene::Value> set;
        std::map<std::string, scene::Declaration> declared;
        scene::Handle member;
        std::map<std::string, scene::Value> placedIn;
    };

    /** A geometry prim the walk read: its objects, its group, and the instance that places it. **/
    struct Shaped {
        PXR_NS::TfToken type;
        std::vector<Made> parts;
        /** The group of its parts, or the null handle for a prim of one part. **/
        scene::Handle group;
        prim::Placing placing;
        /** The instance that places it, or the null handle while it is not rendered. **/
        scene::Handle instance;
        std::map<std::string, scene::Value> placed;

        /** What its instance places: its group, or its one object. **/
        scene::Handle prototype() const;
    };

    /** A prim added: read when it is the root, a camera, geometry or settings, else forgotten. **/
    void added(const Observer::Notice & notice, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** A subtree removed, with its cameras, geometry and settings, and at the root the globals. **/
    void removed(const PXR_NS::SdfPath & path);
    /** A prim dirtied, which is read again whole when the walk holds it. **/
    void dirtied(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readGlobals(const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readCamera(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** Writes a geometry prim's objects and their primvars. Its instance is written by apply(). **/
    void readShape(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** A part's primvars the scene admits, by name. **/
    using Admitted = std::map<std::string, scene::Declaration>;
    /** The primvars of a part the scene admits. Each it does not is logged, after the words. **/
    Admitted admit(const prim::Shape::Part & part, const std::string & about);
    /** Whether a prim read again changes its parts or their kinds, or loses a primvar. **/
    static bool remakes(const Shaped & shaped, const prim::Shape & shape, const std::vector<Admitted> & primvars);
    /** Writes a part's parameters and primvars, and in a group, the instance that places it. **/
    void write(const scene::Handle & group, Made & made, const prim::Shape::Part & part, const Admitted & primvars);
    /** Makes a geometry prim's objects, its group, and the instances that place them in it. **/
    Shaped make(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const prim::Shape & shape);
    /** Removes every camera and geometry prim at or under a path, and forgets settings there. **/
    void removeUnder(const PXR_NS::SdfPath & path);
    void drop(const std::map<PXR_NS::SdfPath, Held>::iterator & camera);
    void drop(const std::map<PXR_NS::SdfPath, Shaped>::iterator & shaped);
    /** Makes, sets or removes a prim's instance by the purposes rendered. Whether it edited. **/
    bool place(const PXR_NS::SdfPath & path, Shaped & shaped, const std::vector<std::string> & purposes);

    /** Writes the cameras and the options from what the walk holds. Whether it edited. **/
    bool apply();
    /** The options' parameters the active settings prim's `moya:` settings give. **/
    std::map<std::string, scene::Value> fromSettings(const prim::Settings * active);
    /**
     * Sets the parameters whose values changed, and sets each parameter set before and not given
     * now back to its fallback. Whether any changed.
     **/
    bool reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters);
    /** Sets the parameters whose values changed. Whether any did. **/
    bool assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters);
    /** Logs a warning once for each text. **/
    void warn(const std::string & text);

    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    scene::Handle options_;
    std::map<std::string, scene::Value> optionsSet_;

    std::map<PXR_NS::SdfPath, Held> cameras_;
    std::map<PXR_NS::SdfPath, Shaped> shapes_;
    std::map<PXR_NS::SdfPath, prim::Settings> settings_;
    PXR_NS::SdfPath activeSettings_;
    PXR_NS::SdfPath primaryCamera_;
    double frame_ { 0.0 };
    std::optional<Framing> framing_;
    // the options' parameters the active settings prim's moya: settings last set
    std::set<std::string> settingsGave_;
    // whether an object was made or removed, or geometry edited, since the last apply()
    bool made_ { false };
    std::set<std::string> warned_;
};

};  // namespace v3d::moya::hydra
