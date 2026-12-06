/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Camera.h"
#include "Observer.h"
#include "Settings.h"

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
 * **It reads cameras, render settings prims and the scene globals.** A `camera` prim is a camera.
 * The root prim's scene globals name the active settings prim, the primary camera and the current
 * frame. The options look through the primary camera, or else the one the active settings prim
 * names. Their frame is the current frame, rounded.
 *
 * **The active settings prim's `moya:` settings are options parameters** of the same name, such
 * as `moya:samples`. A setting the options do not declare, or of a type they do not hold, is
 * logged and changes nothing. A setting no longer given goes back to its fallback. The resolution,
 * the pixel aspect, the crop, the camera and the frame are the pass's and the scene globals', and
 * no setting gives them.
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
        Camera camera;
        std::map<std::string, scene::Value> set;
    };

    /** A prim added: read when it is the root, a camera or a settings prim, else forgotten. **/
    void added(const Observer::Notice & notice, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** A subtree removed, with its cameras and settings prims, and at the root the globals. **/
    void removed(const PXR_NS::SdfPath & path);
    /** A prim dirtied, which is read again whole when the walk holds it. **/
    void dirtied(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readGlobals(const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readCamera(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** Removes every camera at or under a path, and forgets the settings prims there. **/
    void removeUnder(const PXR_NS::SdfPath & path);
    void drop(const std::map<PXR_NS::SdfPath, Held>::iterator & camera);

    /** Writes the cameras and the options from what the walk holds. Whether it edited. **/
    bool apply();
    /** The options' parameters the active settings prim's `moya:` settings give. **/
    std::map<std::string, scene::Value> fromSettings(const Settings * active);
    /** Sets the parameters whose values changed. Whether any did. **/
    bool assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters);
    /** Logs a warning once for each text. **/
    void warn(const std::string & text);

    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    scene::Handle options_;
    std::map<std::string, scene::Value> optionsSet_;

    std::map<PXR_NS::SdfPath, Held> cameras_;
    std::map<PXR_NS::SdfPath, Settings> settings_;
    PXR_NS::SdfPath activeSettings_;
    PXR_NS::SdfPath primaryCamera_;
    double frame_ { 0.0 };
    std::optional<Framing> framing_;
    // the options' parameters the active settings prim's moya: settings last set
    std::set<std::string> settingsGave_;
    // whether an object was made or removed since the last apply()
    bool made_ { false };
    std::set<std::string> warned_;
};

};  // namespace v3d::moya::hydra
