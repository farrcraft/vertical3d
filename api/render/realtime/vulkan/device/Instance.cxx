/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Instance.h"

#include "Loader.h"
#include "Result.h"

#include <api/version/Version.h>

#include <SDL3/SDL_init.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::render::realtime::vulkan::device {

/**
 * What the validation layer has to say, put through the logger at a severity that
 * matches its own. An error here is a real one: the layer only reports an error when the
 * API has been used in a way that is undefined or about to be.
 **/
VKAPI_ATTR VkBool32 VKAPI_CALL Instance::report(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT* data, void* user) {
    static_cast<void>(types);

    Instance* instance = static_cast<Instance*>(user);
    if (instance == nullptr || data == nullptr || data->pMessage == nullptr) {
        return VK_FALSE;
    }

    if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
        instance->logger_->get()->error("vulkan: {}", data->pMessage);
        instance->errors_++;
        if (instance->firstError_.empty()) {
            instance->firstError_ = data->pMessage;
        }
    } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
        instance->logger_->get()->warn("vulkan: {}", data->pMessage);
        instance->warnings_++;
        if (instance->firstWarning_.empty()) {
            instance->firstWarning_ = data->pMessage;
        }
    } else {
        instance->logger_->get()->info("vulkan: {}", data->pMessage);
    }

    // false: the call the layer is complaining about still goes through
    return VK_FALSE;
}

/**
 **/
Instance::Instance(const boost::shared_ptr<v3d::log::Logger>& logger, const std::vector<const char*>& extensions,
    const Loader& loader) :
    instance_(VK_NULL_HANDLE),
    messenger_(VK_NULL_HANDLE),
    logger_(logger),
    validating_(false),
    portability_(false),
    errors_(0),
    warnings_(0) {
    requireExtensions(extensions);

    // the app named itself to SDL as it started. A process that did not, such as a test, has
    // the name SDL gives every app that does not name itself
    const v3d::version::Number number = v3d::version::number();
    const std::uint32_t version = VK_MAKE_API_VERSION(0, number.major, number.minor, number.patch);
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING);
    appInfo.applicationVersion = version;
    appInfo.pEngineName = "Vertical3D";
    appInfo.engineVersion = version;
    appInfo.apiVersion = VK_API_VERSION_1_3;

    // the layer and the extension that carries its messages are both optional. A machine
    // without the SDK installed has neither, and still runs
    const std::vector<std::string> available = offered();
    validating_ = hasValidationLayer(loader) &&
        std::find(available.begin(), available.end(), VK_EXT_DEBUG_UTILS_EXTENSION_NAME) != available.end();

    Enabling enabling = enable(extensions, available, validating_);
    VkResult result = create(loader, appInfo, enabling);
    if (validating_ && result == VK_ERROR_LAYER_NOT_PRESENT) {
        // the loader lists a layer from its manifest alone, and opens the library only here
        logger_->get()->warn("Could not load {}: the Vulkan loader lists it but cannot open its library. Validation is off.",
            validationLayer);
        validating_ = false;
        enabling = enable(extensions, available, validating_);
        result = create(loader, appInfo, enabling);
    }
    check(result, "Unable to create vulkan instance");
    portability_ = enabling.portability;

    logger_->get()->info("Created vulkan instance with {} extension(s), validation {}, portability enumeration {}",
        enabling.extensions.size(), validating_ ? "on" : "off", portability_ ? "on" : "off");

    createMessenger();
}

/**
 **/
Instance::~Instance() {
    if (messenger_ != VK_NULL_HANDLE) {
        PFN_vkDestroyDebugUtilsMessengerEXT destroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
        if (destroy != nullptr) {
            destroy(instance_, messenger_, nullptr);
        }
        messenger_ = VK_NULL_HANDLE;
    }
    if (instance_ != VK_NULL_HANDLE) {
        vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }
}

/**
 **/
VkInstance Instance::handle() const noexcept {
    return instance_;
}

/**
 **/
bool Instance::validating() const noexcept {
    return validating_;
}

/**
 **/
uint32_t Instance::errors() const noexcept {
    return errors_;
}

/**
 **/
uint32_t Instance::warnings() const noexcept {
    return warnings_;
}

/**
 **/
const std::string& Instance::firstError() const noexcept {
    return firstError_;
}

/**
 **/
const std::string& Instance::firstWarning() const noexcept {
    return firstWarning_;
}

/**
 **/
VkResult Instance::create(const Loader& loader, const VkApplicationInfo& app, const Enabling& enabling) {
    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.flags = enabling.flags;
    info.pApplicationInfo = &app;
    info.enabledExtensionCount = static_cast<uint32_t>(enabling.extensions.size());
    info.ppEnabledExtensionNames = enabling.extensions.empty() ? nullptr : enabling.extensions.data();
    if (validating_) {
        info.enabledLayerCount = 1;
        info.ppEnabledLayerNames = &validationLayer;
    }
    return loader.create(&info, nullptr, &instance_);
}

/**
 **/
void Instance::createMessenger() {
    if (!validating_) {
        return;
    }

    PFN_vkCreateDebugUtilsMessengerEXT create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
    if (create == nullptr) {
        logger_->get()->warn("The vulkan validation layer is enabled but its messenger cannot be created");
        return;
    }

    VkDebugUtilsMessengerCreateInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    // info and verbose are left out: they describe what the layer was asked to do rather
    // than a problem, and they would bury the warnings and errors
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = report;
    info.pUserData = this;

    const VkResult result = create(instance_, &info, nullptr, &messenger_);
    if (result != VK_SUCCESS) {
        logger_->get()->warn("Unable to create the vulkan debug messenger - {}", resultString(result));
        messenger_ = VK_NULL_HANDLE;
    }
}

/**
 **/
bool Instance::hasValidationLayer(const Loader& loader) {
    uint32_t count = 0;
    if (loader.layers(&count, nullptr) != VK_SUCCESS || count == 0) {
        return false;
    }

    std::vector<VkLayerProperties> available(count);
    if (loader.layers(&count, available.data()) != VK_SUCCESS) {
        return false;
    }

    for (const VkLayerProperties& layer : available) {
        if (std::strcmp(layer.layerName, validationLayer) == 0) {
            return true;
        }
    }
    return false;
}

/**
 **/
std::vector<std::string> Instance::offered() {
    std::vector<std::string> names;
    uint32_t count = 0;
    if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS || count == 0) {
        return names;
    }

    std::vector<VkExtensionProperties> available(count);
    if (vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data()) != VK_SUCCESS) {
        return names;
    }
    for (const VkExtensionProperties& candidate : available) {
        names.emplace_back(candidate.extensionName);
    }
    return names;
}

/**
 **/
Instance::Enabling Instance::enable(const std::vector<const char*>& requested, const std::vector<std::string>& offered,
    bool validating) {
    Enabling enabling;
    enabling.extensions = requested;
    if (validating) {
        enabling.extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }
    // asked for only where the loader offers it, because an older loader will not create an
    // instance with an extension it does not recognise
    if (std::find(offered.begin(), offered.end(), VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) != offered.end()) {
        enabling.extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        enabling.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
        enabling.portability = true;
    }
    return enabling;
}

/**
 **/
bool Instance::portability() const noexcept {
    return portability_;
}

/**
 **/
void Instance::requireExtensions(const std::vector<const char*>& extensions) {
    uint32_t count = 0;
    VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    check(result, "Unable to count vulkan instance extensions", VK_INCOMPLETE);

    std::vector<VkExtensionProperties> available(count);
    if (count > 0) {
        result = vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());
        check(result, "Unable to enumerate vulkan instance extensions", VK_INCOMPLETE);
    }

    std::stringstream missing;
    size_t missingCount = 0;
    for (const char* extension : extensions) {
        bool found = false;
        for (const VkExtensionProperties& candidate : available) {
            if (std::strcmp(extension, candidate.extensionName) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            if (missingCount > 0) {
                missing << ", ";
            }
            missing << extension;
            missingCount++;
        }
    }

    if (missingCount > 0) {
        std::stringstream msg;
        msg << "The vulkan loader is missing required instance extension(s) - " << missing.str();
        throw Refused(msg.str());
    }
}

};  // namespace v3d::render::realtime::vulkan::device
