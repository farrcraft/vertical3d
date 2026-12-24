/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Translate.h"

#include <api/material/OpenPbr.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "internal/Translation.h"

namespace v3d::material::materialx {

namespace {

namespace mx = MaterialX;

/** The suffix each output of a translation has after the OpenPBR input it feeds. **/
constexpr std::string_view kOut = "_out";

using Translation = internal::Translation;
using Passed = internal::Translation::Passed;

constexpr std::array kTranslations {
    Translation { .definition = "ND_standard_surface_surfaceshader",
        .translator = "ND_standard_surface_to_open_pbr_surface",
        .passed = { Passed { .from = "normal", .to = "geometry_normal" }, Passed { .from = "tangent", .to = "geometry_tangent" },
            Passed { .from = "coat_normal", .to = "geometry_coat_normal" }, Passed { .from = "thin_walled", .to = "geometry_thin_walled" },
            // the shader's dispersion is an Abbe number, none at zero, so it is OpenPBR's Abbe
            // number at a scale of one
            Passed { .from = "transmission_dispersion", .to = "transmission_dispersion_abbe_number", .valued = true },
            Passed { .to = "transmission_dispersion_scale", .fixed = "1" } } },
    Translation { .definition = "ND_UsdPreviewSurface_surfaceshader", .translator = "ND_UsdPreviewSurface_to_open_pbr_surface",
        // the opacity is OpenPBR's in either of its modes
        .passed = {},
        .either = "opacityMode" },
    Translation { .definition = "ND_gltf_pbr_surfaceshader",
        .translator = "ND_gltf_pbr_to_open_pbr_surface",
        .passed = { Passed { .from = "normal", .to = "geometry_normal" }, Passed { .from = "tangent", .to = "geometry_tangent" },
            Passed { .from = "clearcoat_normal", .to = "geometry_coat_normal" } } },
};

/** The translation of a definition, or none. **/
const Translation* translationOf(const std::string& definition) {
    for (const Translation& translation : kTranslations) {
        if (definition == translation.definition) {
            return &translation;
        }
    }
    return nullptr;
}

/**
 * Gives an input of a node what an input of another gives: the node and the output that feed it,
 * or its value with its colour space. Nothing when the other gives neither.
 **/
void copyInput(const mx::NodePtr& to, const mx::InputPtr& declared, const mx::InputPtr& from) {
    if (!from) {
        return;
    }
    // an output of a node graph, which a node outside the graph names through the graph
    if (from->hasNodeGraphString()) {
        const mx::InputPtr input = to->addInputFromNodeDef(declared->getName());
        input->removeAttribute(mx::ValueElement::VALUE_ATTRIBUTE);
        input->setNodeGraphString(from->getNodeGraphString());
        if (from->hasOutputString()) {
            input->setOutputString(from->getOutputString());
        }
        return;
    }
    const mx::NodePtr feeding = from->getConnectedNode();
    if (feeding) {
        const mx::InputPtr input = to->addInputFromNodeDef(declared->getName());
        input->removeAttribute(mx::ValueElement::VALUE_ATTRIBUTE);
        input->setConnectedNode(feeding);
        if (from->hasOutputString()) {
            input->setOutputString(from->getOutputString());
        }
        return;
    }
    if (!from->hasValueString()) {
        return;
    }
    const mx::InputPtr input = to->setInputValue(declared->getName(), from->getValueString(), declared->getType());
    if (from->hasColorSpace()) {
        input->setColorSpace(from->getColorSpace());
    }
}

/**
 * Gives an input of OpenPBR's node what a shader node passes to it, as Translation::Passed says,
 * from the shader's input or its definition's default, or the fixed value.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OpenPBR's node, then the shader's
void pass(const mx::NodePtr& out, const mx::NodePtr& surface, const mx::NodeDefPtr& openPbr, const Passed& passed) {
    const mx::InputPtr declared = passed.to != nullptr ? openPbr->getActiveInput(passed.to) : nullptr;
    if (!declared) {
        return;
    }
    if (passed.from == nullptr) {
        if (passed.fixed != nullptr) {
            out->setInputValue(declared->getName(), std::string(passed.fixed), declared->getType());
        }
        return;
    }
    const mx::InputPtr given = surface->getInput(passed.from);
    if (passed.valued) {
        const mx::NodeDefPtr def = surface->getNodeDef();
        copyInput(out, declared, given || !def ? given : def->getActiveInput(passed.from));
        return;
    }
    // a normal or a tangent no node feeds is the shading point's own, as OpenPBR's default is
    if (given && (given->getConnectedNode() || declared->getType() == "boolean")) {
        copyInput(out, declared, given);
    }
}

/** A node definition of a document's libraries, or of the document itself when it has none. **/
mx::NodeDefPtr definitionIn(const mx::DocumentPtr& document, const std::string& name) {
    const mx::ConstDocumentPtr libraries = document->getDataLibrary();
    return libraries ? libraries->getNodeDef(name) : document->getNodeDef(name);
}

};  // namespace

std::string translatorOf(const std::string& definition) {
    const Translation* translation = translationOf(definition);
    return translation != nullptr ? std::string(translation->translator) : std::string();
}

std::vector<std::string> untranslated(const MaterialX::NodePtr& surface) {
    std::vector<std::string> names;
    const mx::NodeDefPtr def = surface->getNodeDef();
    const Translation* translation = def ? translationOf(def->getName()) : nullptr;
    if (translation == nullptr) {
        return names;
    }
    const mx::NodeDefPtr translator = definitionIn(surface->getDocument(), translation->translator);
    if (!translator) {
        return names;
    }
    for (const mx::InputPtr& input : surface->getInputs()) {
        const std::string& name = input->getName();
        const bool passes = std::ranges::any_of(translation->passed, [&name](const Passed& passed) {
            return passed.from != nullptr && name == passed.from;
        });
        const bool taken = passes || translator->getActiveInput(name) || (translation->either != nullptr && name == translation->either);
        const mx::InputPtr declared = def->getActiveInput(name);
        const mx::ValuePtr value = input->getValue();
        const mx::ValuePtr rest = declared ? declared->getValue() : nullptr;
        const bool atRest = value && rest && value->getValueString() == rest->getValueString();
        if (!taken && !atRest) {
            names.push_back(name);
        }
    }
    return names;
}

MaterialX::NodePtr translated(const MaterialX::DocumentPtr& document, const MaterialX::NodePtr& surface, std::vector<std::string>& reports) {
    const mx::NodeDefPtr def = surface->getNodeDef();
    return translated(document, surface, def ? translatorOf(def->getName()) : std::string(), reports);
}

MaterialX::NodePtr translated(const MaterialX::DocumentPtr& document, const MaterialX::NodePtr& surface, const std::string& translator, std::vector<std::string>& reports) {
    const mx::NodeDefPtr def = surface->getNodeDef();
    if (translator.empty() || !def) {
        return surface;
    }
    const Translation* translation = translationOf(def->getName());
    const std::array<Passed, Translation::kMostPassed> passing = translation != nullptr ? translation->passed : std::array<Passed, Translation::kMostPassed> {};
    const mx::NodeDefPtr translatorDef = definitionIn(document, translator);
    const mx::NodeDefPtr openPbr = definitionIn(document, std::string(kOpenPbrSurface));
    if (!translatorDef || !openPbr) {
        reports.push_back("the libraries hold no " + translator + ", so " + surface->getName() + " is not translated onto OpenPBR");
        return surface;
    }
    const mx::NodePtr translatingNode = document->addNodeInstance(translatorDef, document->createValidChildName(surface->getName() + "_translation"));
    for (const mx::InputPtr& declared : translatorDef->getActiveInputs()) {
        const mx::InputPtr given = surface->getInput(declared->getName());
        copyInput(translatingNode, declared, given ? given : def->getActiveInput(declared->getName()));
    }
    const mx::NodePtr out = document->addNodeInstance(openPbr, document->createValidChildName(surface->getName() + "_open_pbr"));
    for (const mx::OutputPtr& output : translatorDef->getActiveOutputs()) {
        const std::string& name = output->getName();
        if (name.size() <= kOut.size() || !name.ends_with(kOut)) {
            continue;
        }
        const std::string target = name.substr(0, name.size() - kOut.size());
        const bool passes = std::ranges::any_of(passing, [&target](const Passed& passed) {
            return passed.to != nullptr && target == passed.to;
        });
        if (passes || !openPbr->getActiveInput(target)) {
            continue;
        }
        const mx::InputPtr input = out->addInputFromNodeDef(target);
        input->removeAttribute(mx::ValueElement::VALUE_ATTRIBUTE);
        input->setConnectedNode(translatingNode);
        input->setOutputString(name);
    }
    for (const Passed& passed : passing) {
        pass(out, surface, openPbr, passed);
    }
    document->removeNode(surface->getName());
    return out;
}

};  // namespace v3d::material::materialx
