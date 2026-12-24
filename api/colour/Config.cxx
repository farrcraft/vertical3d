/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>

#include <api/colour/Transform.h>
#include <api/colour/internal/Configuration.h>
#include <api/colour/internal/Processor.h>
#include <api/type/Failure.h>
#include <OpenColorIO/OpenColorIO.h>

#include <expected>
#include <string>
#include <utility>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::colour {

namespace {

namespace ocio = OCIO_NAMESPACE;

/** A processor's CPU form, at 32-bit floats, as a Transform. **/
Transform transformOf(const ocio::ConstProcessorRcPtr & processor) {
    return Transform(boost::make_shared<const internal::Processor>(processor->getDefaultCPUProcessor()));
}

};  // namespace

Config::Config() : config_(boost::make_shared<const internal::Configuration>(ocio::Config::CreateFromFile(std::string(kBuiltIn).c_str()), true)) {
}

Config::Config(boost::shared_ptr<const internal::Configuration> config) : config_(std::move(config)) {
}

std::expected<Config, v3d::type::Failure> Config::open(const std::string & path) {
    try {
        // OpenColorIO reads an ocio:// name as one of its built-in configurations
        const bool builtIn = path.starts_with("ocio://");
        const ocio::ConstConfigRcPtr config = ocio::Config::CreateFromFile(path.c_str());
        config->validate();
        Config out(boost::make_shared<const internal::Configuration>(config, builtIn));
        // every conversion into or out of ACEScg passes through the working space
        static_cast<void>(out.working());
        static_cast<void>(out.output());
        return out;
    } catch (const ocio::Exception & error) {
        return v3d::type::fail("the colour configuration " + path + " cannot be used: " + error.what());
    }
}

std::string Config::name() const {
    return config_->get()->getName();
}

std::string Config::workingSpace() const {
    const ocio::ConstColorSpaceRcPtr space = config_->get()->getColorSpace(ocio::ROLE_SCENE_LINEAR);
    return space ? space->getName() : std::string();
}

std::string Config::workingInteropId() const {
    const ocio::ConstColorSpaceRcPtr space = config_->get()->getColorSpace(ocio::ROLE_SCENE_LINEAR);
    return space ? space->getInteropID() : std::string();
}

std::string Config::spaceOf(const std::string & interopId) const {
    const ocio::ConstConfigRcPtr & config = config_->get();
    for (int i = 0; i < config->getNumColorSpaces(ocio::SEARCH_REFERENCE_SPACE_ALL, ocio::COLORSPACE_ALL); ++i) {
        const char * name = config->getColorSpaceNameByIndex(ocio::SEARCH_REFERENCE_SPACE_ALL, ocio::COLORSPACE_ALL, i);
        const ocio::ConstColorSpaceRcPtr space = config->getColorSpace(name);
        if (space && interopId == space->getInteropID()) {
            return name;
        }
    }
    return {};
}

std::string Config::ruledSpace(const std::string & file) const {
    const ocio::ConstConfigRcPtr & config = config_->get();
    if (config_->builtIn() || config->filepathOnlyMatchesDefaultRule(file.c_str())) {
        return {};
    }
    const std::string name = config->getColorSpaceFromFilepath(file.c_str());
    const ocio::ConstColorSpaceRcPtr space = config->getColorSpace(name.c_str());
    const std::string id = space ? space->getInteropID() : std::string();
    return id.empty() ? name : id;
}

std::expected<bool, v3d::type::Failure> Config::data(const std::string & space) const {
    const ocio::ConstColorSpaceRcPtr found = config_->get()->getColorSpace(space.c_str());
    if (!found) {
        return v3d::type::fail("the colour configuration has no colour space " + space);
    }
    return found->isData();
}

std::expected<Transform, v3d::type::Failure> Config::input(const std::string & space) const {
    if (space.empty()) {
        return working();
    }
    try {
        return transformOf(ocio::Config::GetProcessorToBuiltinColorSpace(config_->get(), space.c_str(), kAcescg));
    } catch (const ocio::Exception & error) {
        return v3d::type::fail("the colour space " + space + " cannot be converted: " + error.what());
    }
}

Transform Config::working() const {
    return transformOf(ocio::Config::GetProcessorToBuiltinColorSpace(config_->get(), workingSpace().c_str(), kAcescg));
}

Transform Config::output() const {
    return transformOf(ocio::Config::GetProcessorFromBuiltinColorSpace(kAcescg, config_->get(), workingSpace().c_str()));
}

std::expected<Transform, v3d::type::Failure> Config::outputIn(const std::string & space) const {
    try {
        return transformOf(ocio::Config::GetProcessorFromBuiltinColorSpace(kAcescg, config_->get(), space.c_str()));
    } catch (const ocio::Exception & error) {
        return v3d::type::fail("the colour space " + space + " cannot be converted: " + error.what());
    }
}

std::string Config::defaultDisplay() const {
    return config_->get()->getDefaultDisplay();
}

std::string Config::defaultView(const std::string & display) const {
    return config_->get()->getDefaultView(display.c_str());
}

std::expected<Transform, v3d::type::Failure> Config::display(const std::string & display, const std::string & view) const {
    // ACEScg into the working space, then the working space through the display's view
    const ocio::ConstProcessorRcPtr toWorking =
        ocio::Config::GetProcessorFromBuiltinColorSpace(kAcescg, config_->get(), workingSpace().c_str());
    const ocio::GroupTransformRcPtr group = ocio::GroupTransform::Create();
    group->appendTransform(toWorking->createGroupTransform());
    const ocio::DisplayViewTransformRcPtr shown = ocio::DisplayViewTransform::Create();
    shown->setSrc(workingSpace().c_str());
    shown->setDisplay(display.c_str());
    shown->setView(view.c_str());
    group->appendTransform(shown);
    try {
        return transformOf(config_->get()->getProcessor(group));
    } catch (const ocio::Exception & error) {
        return v3d::type::fail("the colour configuration cannot show the view " + view + " of the display " + display + ": " + error.what());
    }
}

};  // namespace v3d::colour
