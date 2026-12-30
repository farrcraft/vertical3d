/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Validate.h"

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usdValidation/usdGeomValidators/validatorTokens.h>
#include <pxr/usdValidation/usdLuxValidators/validatorTokens.h>
#include <pxr/usdValidation/usdShadeValidators/validatorTokens.h>
#include <pxr/usdValidation/usdSkelValidators/validatorTokens.h>
#include <pxr/usdValidation/usdUtilsValidators/validatorTokens.h>
#include <pxr/usdValidation/usdValidation/context.h>
#include <pxr/usdValidation/usdValidation/error.h>
#include <pxr/usdValidation/usdValidation/registry.h>
#include <pxr/usdValidation/usdValidation/validator.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::interchange::usd::test {

void validate(const std::string& path) {
    // the plugin that defines UsdPreviewSurface's nodes is not shipped with the library, and is
    // registered before the first check asks for the definitions. OpenUSD registers it itself when
    // its own library is beside the plugins, and RegisterPlugins() then returns none, so the
    // plugin is looked up by its name
    static const bool registered = [] {
        pxr::PlugRegistry& plugins = pxr::PlugRegistry::GetInstance();
        plugins.RegisterPlugins(V3D_USD_SHADERS);
        return static_cast<bool>(plugins.GetPluginWithName("usdShaders"));
    }();
    BOOST_REQUIRE_MESSAGE(registered, std::string("OpenUSD has no plugin at ") + V3D_USD_SHADERS);
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    // the validators are named from each library's own list, so the libraries are loaded
    pxr::TfTokenVector names = pxr::UsdGeomValidatorNameTokens->allTokens;
    const pxr::TfTokenVector& lights = pxr::UsdLuxValidatorNameTokens->allTokens;
    const pxr::TfTokenVector& shading = pxr::UsdShadeValidatorNameTokens->allTokens;
    const pxr::TfTokenVector& skeletons = pxr::UsdSkelValidatorNameTokens->allTokens;
    const pxr::TfTokenVector& utilities = pxr::UsdUtilsValidatorNameTokens->allTokens;
    names.insert(names.end(), lights.begin(), lights.end());
    names.insert(names.end(), shading.begin(), shading.end());
    names.insert(names.end(), skeletons.begin(), skeletons.end());
    names.insert(names.end(), utilities.begin(), utilities.end());
    const std::vector<const pxr::UsdValidationValidator*> validators = pxr::UsdValidationRegistry::GetInstance().GetOrLoadValidatorsByName(names);
    BOOST_REQUIRE_EQUAL(validators.size(), names.size());
    const pxr::UsdValidationContext context(validators);
    for (const pxr::UsdValidationError& error : context.Validate(stage)) {
        BOOST_ERROR(path + ": " + error.GetErrorAsString());
    }
}

};  // namespace v3d::interchange::usd::test
