/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Samples.h>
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
#include <utility>
#include <vector>

#include "Fields.h"
#include "prim/Camera.h"
#include "prim/Instancer.h"
#include "prim/Light.h"
#include "Materials.h"
#include "prim/Motion.h"
#include "Observer.h"
#include "prim/Placing.h"
#include "Products.h"
#include "prim/Settings.h"
#include "prim/Shape.h"
#include "Setter.h"
#include "Subsets.h"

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
 * **It reads cameras, geometry, volume fields, materials, lights, render settings prims and
 * the scene globals.** A `camera` prim is a camera. A geometry prim, as `Shape` reads one, is
 * its geometry with an `instance` that places it. A `material` prim is moya's material and its
 * network, as `Materials` makes them. The root prim's scene globals name the active settings
 * prim, the primary camera and the current frame. The options look through the camera the pass
 * names, or else the primary camera, or else the one the active settings prim names. Their frame
 * is the current frame, rounded.
 *
 * **The active settings prim's `moya:` settings are options parameters** of the same name, such
 * as `moya:samples`. A setting the options do not declare, or of a type they do not hold, is
 * logged and changes nothing. A setting no longer given goes back to its fallback. The resolution,
 * the pixel aspect, the crop, the camera and the frame are the pass's and the scene globals', and
 * no setting gives them.
 *
 * **A geometry prim is placed by an instance of the same name** while it is visible and of a
 * purpose the active settings prim includes. The instance holds its flattened transform and
 * whether it is double-sided, and places the prim's one object or its group. It names the
 * material bound to the prim for the first of the active settings prim's binding purposes that
 * binds one, or none when the walk holds no material of that path. A mesh whose geometry subsets
 * are bound to materials is given a slot for each face, and its instance lists the mesh's own
 * material and then each subset's, as `Subsets` numbers them. A prim whose parts or kinds
 * change, or that loses a primvar, is made again, since the scene cannot take a primvar back. A
 * parameter a prim no longer gives goes back to its fallback.
 *
 * **Each prototype an instancer names is a `group`**, named by the prototype's root and
 * `.prototype`. A geometry prim or an instancer that an instancer places lies in the group of its
 * prototype, and is placed there by its flattened transform, which starts at the prototype's root.
 * A prim whose instancer the walk does not hold, or that names a prototype its instancer does not,
 * is not placed.
 *
 * **Each instance an instancer places is an `instance`** of its prototype's group, while the
 * instancer is visible, of a purpose included, and placed itself. An instance of a native
 * instancer is named by where it lies in the stage, and any other by the instancer's path and its
 * index in brackets, such as `/trees[3]`. An instancer that lies in a prototype places its
 * instances in that prototype's group, so instancers nest.
 *
 * **Each OpenVDB field prim is an `openVDBAsset`** of its path. A volume names the fields its
 * bindings name, each by its binding's name, once the walk holds the field prims. A binding to a
 * prim that is no OpenVDB field is logged and left out.
 *
 * **Each UsdLux light is moya's light of the same kind**, named by its path, while it is visible
 * and no instancer places it. A geometry prim that is a mesh light is a `meshLight` of its path
 * as well, which names the prim's geometry, while the prim is placed and is of one part. A light
 * whose light link holds less than everything lights only the instances in its category: those
 * of each geometry prim in it, and every instance of each instancer in it. Its shadow link names
 * what casts its shadows alike, and a light that casts no shadows names none.
 *
 * **What moves is sampled over the sampling interval**: the active settings prim's unioned
 * sampling interval, or else the shutter of the camera the options look through, or else none.
 * A transform, a geometry prim's points and widths, and an instancer's instances are sampled at
 * the times the scene index gives over it, and hold one value when they do not vary. Every
 * camera, geometry prim, light and instancer is read again when the interval changes.
 *
 * **The active settings prim's products and vars are outputs and channels**, as `Products` makes
 * them, and so are the AOVs a pass binds. Every settings prim is read again when the globals' frame
 * changes, since a product's file may have a value for each frame.
 *
 * **A parameter is set only when its value changed**, so a prim read again with nothing new edits
 * nothing.
 **/
class Walk final {
 public:
    /**
     * What a render pass frames: the options' resolution, crop window and pixel aspect, and the
     * policy that makes an aperture the frame's aspect, when the host gives one. It names the
     * camera the pass looks through, or the empty path when the pass names none.
     **/
    struct Framing {
        glm::ivec2 resolution { 0 };
        glm::vec4 crop { 0.0F, 1.0F, 0.0F, 1.0F };
        float pixelAspect { 1.0F };
        std::optional<PXR_NS::CameraUtilConformWindowPolicy> policy;
        PXR_NS::SdfPath camera;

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

    /** Makes the channels the AOVs a pass binds read. Whether it edited. **/
    bool bind(const std::vector<Products::Bound> & aovs);

    /** The name of the channel a bound AOV reads, or empty for one that reads none. **/
    std::string read(const std::string & aov) const;

    /**
     * The options parameters a host's settings set, whatever the settings prim says, from the
     * next take(). Whether they changed.
     **/
    bool override(const std::map<std::string, scene::Value> & options);

    /**
     * The colour space a material's colour that names none is in, or empty for moya's working
     * space, from the next take(), which reads every material again when it changed.
     **/
    void unnamedSpace(const std::string & space);

 private:
    /** A camera prim the walk read, its object, and the parameters it last set there. **/
    struct Held {
        scene::Handle handle;
        prim::Camera camera;
        std::map<std::string, scene::Samples> set;
    };

    /**
     * One object of a geometry prim's: its kind, what the walk last set on it and declared there,
     * and in a group, the instance that places it there.
     **/
    struct Made {
        std::string kind;
        scene::Handle geometry;
        std::map<std::string, scene::Samples> set;
        std::map<std::string, scene::Declaration> declared;
        scene::Handle member;
        std::map<std::string, scene::Value> placedIn;
        /** A volume's fields, by the names it reads them by. **/
        std::vector<std::pair<std::string, PXR_NS::SdfPath>> fields;
        /** A mesh's faces as its prim gives them. **/
        prim::Mesh::Faces faces;
        /** What the walk last set from other prims: a volume's fields, or a mesh's slots. **/
        std::map<std::string, scene::Value> bound;
    };

    /** A light the walk read, the object it made of it, and what it last set there. **/
    struct Lit {
        prim::Light light;
        /** Its object, or the null handle while it is not rendered. **/
        scene::Handle handle;
        std::string kind;
        std::map<std::string, scene::Samples> set;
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
        std::map<std::string, scene::Samples> placed;
        /** Its mesh light, while it is one. **/
        std::optional<Lit> glow;

        /** What its instance places: its group, or its one object. **/
        scene::Handle prototype() const;
    };

    /** One instance an instancer places, and the parameters the walk last set on it. **/
    struct Placement {
        scene::Handle instance;
        std::map<std::string, scene::Samples> set;
    };

    /** An instancer prim the walk read, and its instances by their names. **/
    struct Instancing {
        prim::Instancer instancer;
        std::map<std::string, Placement> placements;
    };

    /**
     * A prim added: read when it is the root, a camera, geometry, a field, a light, an instancer,
     * a material or settings.
     **/
    void added(const Observer::Notice & notice, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** A subtree removed, with what the walk holds under it, and at the root the globals. **/
    void removed(const PXR_NS::SdfPath & path);
    /** A prim dirtied, which is read again whole when the walk holds it. **/
    void dirtied(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readGlobals(const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readCamera(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readLight(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** Reads whether a geometry prim is a mesh light, and its light while it is. **/
    void readGlow(const PXR_NS::SdfPath & path, Shaped & shaped, const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim);
    void readInstancer(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
    void readMaterial(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index);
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
    /**
     * Removes each camera, geometry, field, light, instancer, material and settings prim under a
     * path.
     **/
    void removeUnder(const PXR_NS::SdfPath & path);
    void drop(const std::map<PXR_NS::SdfPath, Held>::iterator & camera);
    void drop(const std::map<PXR_NS::SdfPath, Shaped>::iterator & shaped);
    void drop(const std::map<PXR_NS::SdfPath, Instancing>::iterator & instancing);
    void drop(const std::map<PXR_NS::SdfPath, Lit>::iterator & lit);
    /** Removes a light's object, if it made one. **/
    void unlight(Lit & lit);
    /**
     * The materials an instance lists for a prim: the prim's own, and then that of each of its
     * subsets that takes a slot. A subset no purpose binds takes the prim's own.
     **/
    std::vector<scene::Handle> materialsOf(const PXR_NS::SdfPath & path, const prim::Placing & placing, const std::vector<std::string> & purposes);
    /**
     * Where a prim is placed: the null handle for the world, the group of the prototype it lies
     * in, or nothing when it is not placed.
     **/
    std::optional<scene::Handle> groupOf(const PXR_NS::SdfPath & path, const prim::Placing & placing) const;
    /** Whether a prim placed somewhere is rendered, by its visibility and its purpose. **/
    static bool rendered(const prim::Placing & placing, const std::vector<std::string> & purposes);
    /**
     * Makes, sets or removes a prim's instance by the purposes the settings render, naming the
     * material of their binding purposes. Whether it edited.
     **/
    bool place(const PXR_NS::SdfPath & path, Shaped & shaped, const prim::Settings & settings);
    /** The instances an instancer places, by their names, with their parameters. **/
    std::map<std::string, prim::Sampled> instancesOf(const PXR_NS::SdfPath & path, const prim::Instancer & instancer, const std::vector<std::string> & purposes);
    /** Removes an instancer's instances it no longer places. Whether it edited. **/
    bool unplace(Instancing & instancing, const std::map<std::string, prim::Sampled> & wanted);
    /** Makes or sets the instances an instancer places. Whether it edited. **/
    bool place(const PXR_NS::SdfPath & path, Instancing & instancing, const std::map<std::string, prim::Sampled> & wanted);
    /** Makes a group for each prototype an instancer names that has none. Whether it edited. **/
    bool makePrototypes();
    /**
     * Removes the group of each prototype no instancer names. It is called once every prim is
     * placed, when no instance names such a group. Whether it edited.
     **/
    bool removePrototypes();
    /** The instances in each light link category, by the category, in the order of their prims. **/
    using Categorised = std::map<PXR_NS::TfToken, std::vector<scene::Handle>>;
    Categorised categorised() const;
    /**
     * Makes, sets or removes a light's object, as it is wanted, naming a mesh light's geometry and
     * the instances its links hold. Whether it edited.
     **/
    bool shine(Lit & lit, const std::string & name, bool wanted, const scene::Handle & geometry, const Categorised & linked);
    /** Makes, sets or removes every light's object. Whether it edited. **/
    bool shineAll();

    /** Names each volume's fields that the walk holds. Whether it edited. **/
    bool bindAll();
    /**
     * Gives each mesh's faces their slots, when a mesh or a subset was read or removed since the
     * last. Whether it edited.
     **/
    bool slotAll();
    /** Places every geometry prim and instance by the settings rendered. Whether it edited. **/
    bool placeAll(const prim::Settings & rendering);
    /** Writes the cameras and the options from what the walk holds. Whether it edited. **/
    bool apply();
    /**
     * The camera the options look through: the pass's, or else the primary camera, or else the
     * one the active settings prim names, or none.
     **/
    const Held * looking() const;
    /** The interval the scene index gives what moves over, as the walk's globals name it. **/
    prim::Interval intervalOf(const PXR_NS::HdSceneIndexBaseRefPtr & index) const;
    /** Reads every camera, geometry prim, light and instancer again, over a new interval. **/
    void sampleAgain(const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** Reads every material again, in a new unnamed space. **/
    void respace(const PXR_NS::HdSceneIndexBaseRefPtr & index);
    /** The options' parameters the active settings prim's `moya:` settings give. **/
    std::map<std::string, scene::Value> fromSettings(const prim::Settings * active);
    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    // made before the materials, which set their objects through it
    Setter setter_;
    Materials materials_;
    Subsets subsets_;
    Fields fields_;
    Products products_;
    scene::Handle options_;
    std::map<std::string, scene::Value> optionsSet_;

    std::map<PXR_NS::SdfPath, Held> cameras_;
    std::map<PXR_NS::SdfPath, Shaped> shapes_;
    std::map<PXR_NS::SdfPath, Instancing> instancers_;
    std::map<PXR_NS::SdfPath, Lit> lights_;
    // the group of each prototype the instancers name, by its root
    std::map<PXR_NS::SdfPath, scene::Handle> prototypes_;
    std::map<PXR_NS::SdfPath, prim::Settings> settings_;
    PXR_NS::SdfPath activeSettings_;
    PXR_NS::SdfPath primaryCamera_;
    double frame_ { 0.0 };
    // what moves is sampled over it
    prim::Interval interval_;
    std::optional<Framing> framing_;
    // the space a material's colour that names none is in, and whether the materials were read
    // in it
    std::string unnamed_;
    bool respaced_ { true };
    // the options' parameters the active settings prim's moya: settings last set
    std::set<std::string> settingsGave_;
    // the options parameters the host's settings set
    std::map<std::string, scene::Value> overridden_;
    // whether every mesh's slots follow what the walk holds
    bool slotted_ { true };
    // whether an object was made or removed, or geometry edited, since the last apply()
    bool made_ { false };
};

};  // namespace v3d::moya::hydra
