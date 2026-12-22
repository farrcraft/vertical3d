/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>

#include <string>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::objectIn;
using hosted::stageOf;

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// a volume names each field its bindings name, by the binding's name, and each field is an
// openVDBAsset of its file and its grid
BOOST_AUTO_TEST_CASE(hydra_a_volume_names_its_fields_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Volume "smoke" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel field:density = </smoke/density>
    rel field:heat = </smoke/temperature>
    def OpenVDBAsset "density" {
        asset filePath = @smoke.vdb@
        token fieldName = "density"
    }
    def OpenVDBAsset "temperature" {
        asset filePath = @smoke.vdb@
        token fieldName = "temperature"
    }
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string volume = "volume \"/smoke\"";
    holds(described, volume, "fieldNames string[2] = \"density\" \"heat\"");
    holds(described, volume, "fields handle[2] = openVDBAsset \"/smoke/density\" openVDBAsset \"/smoke/temperature\"");
    holds(described, "openVDBAsset \"/smoke/density\"", "filePath string = \"smoke.vdb\"");
    holds(described, "openVDBAsset \"/smoke/density\"", "fieldName string = \"density\"");
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"temperature\"");
    holds(described, "instance \"/smoke\"", "prototype handle = " + volume);
    holds(described, "instance \"/smoke\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");

    // an edit to a field sets the field, and the volume still names it
    stage->GetPrimAtPath(PXR_NS::SdfPath("/smoke/temperature")).GetAttribute(PXR_NS::TfToken("fieldName")).Set(PXR_NS::TfToken("heat"));
    described = host.describe();
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"heat\"");
    holds(described, volume, "fields handle[2] = openVDBAsset \"/smoke/density\" openVDBAsset \"/smoke/temperature\"");

    // a binding taken away is a field the volume no longer names, and a field prim removed is gone
    PXR_NS::UsdPrim smoke = stage->GetPrimAtPath(PXR_NS::SdfPath("/smoke"));
    smoke.RemoveProperty(PXR_NS::TfToken("field:heat"));
    stage->RemovePrim(PXR_NS::SdfPath("/smoke/density"));
    described = host.describe();
    holds(described, volume, "fieldNames string[0] =");
    holds(described, volume, "fields handle[0] =");
    BOOST_TEST(objectIn(described, "openVDBAsset \"/smoke/density\"").empty(), described);
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"heat\"");

    // a binding to a prim that is no field is left out
    smoke.CreateRelationship(PXR_NS::TfToken("field:heat")).SetTargets({ PXR_NS::SdfPath("/smoke") });
    described = host.describe();
    holds(described, volume, "fields handle[0] =");
}

// a volume's medium is the volume terminal of the material bound to it
BOOST_AUTO_TEST_CASE(hydra_a_volume_takes_its_material_test) {
    const std::string described = Host(stageOf(R"(def Volume "fog" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    rel field:density = </fog/density>
    rel material:binding = </Fog>
    def OpenVDBAsset "density" {
        asset filePath = @fog.vdb@
        token fieldName = "density"
    }
}
def Material "Fog" {
    token outputs:mtlx:volume.connect = </Fog/Medium.outputs:out>
    def Shader "Medium" {
        uniform token info:id = "ND_volume"
        token outputs:out
    }
}
)"), 4, 2).describe();
    holds(described, "instance \"/fog\"", "material handle[1] = material \"/Fog\"");
    holds(described, "material \"/Fog\"", "volume handle = shader \"/Fog/Medium\"");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
