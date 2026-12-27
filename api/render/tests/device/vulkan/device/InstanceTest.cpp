/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Instance.h>

#include <SDL3/SDL_stdinc.h>

#include <spdlog/sinks/ostream_sink.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

/** The variables that name where the loader looks for layers. **/
constexpr std::array<const char*, 2> NAMES{ "VK_LAYER_PATH", "VK_ADD_LAYER_PATH" };

/** What the manifest below calls its layer, which tells it from an installed one. **/
constexpr const char* DESCRIPTION = "v3d layer with no library";

/**
 * The only place the loader finds layers: a directory whose one manifest gives the validation
 * layer a library that does not exist. The library is named by its full path, because
 * the loader on Windows reports a missing one with no directory as a lack of memory. The
 * variables are put back when the case ends.
 **/
struct BrokenLayer final {
    BrokenLayer() : root(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d-layer-%%%%%%%%")) {
        for (std::size_t index = 0; index < NAMES.size(); index++) {
            if (const char* value = SDL_getenv_unsafe(NAMES[index]); value != nullptr) {
                before[index] = value;
            }
            SDL_unsetenv_unsafe(NAMES[index]);
        }
        boost::filesystem::create_directories(root);
        boost::filesystem::ofstream(root / "VkLayer_missing.json")
            << R"({"file_format_version": "1.2.0", "layer": {"name": "VK_LAYER_KHRONOS_validation", "type": "GLOBAL", )"
            << R"("library_path": )" << std::quoted((root / "v3d_no_such_layer_library").string()) << R"(, "api_version": "1.3.0", "implementation_version": "1", )"
            << R"("description": ")" << DESCRIPTION << R"("}})";
        SDL_setenv_unsafe(NAMES[0], root.string().c_str(), 1);
    }

    ~BrokenLayer() {
        for (std::size_t index = 0; index < NAMES.size(); index++) {
            if (const std::optional<std::string>& value = before[index]; value.has_value()) {
                SDL_setenv_unsafe(NAMES[index], value->c_str(), 1);
            } else {
                SDL_unsetenv_unsafe(NAMES[index]);
            }
        }
        boost::system::error_code error;
        boost::filesystem::remove_all(root, error);
    }

    BrokenLayer(const BrokenLayer&) = delete;
    BrokenLayer& operator=(const BrokenLayer&) = delete;
    BrokenLayer(BrokenLayer&&) = delete;
    BrokenLayer& operator=(BrokenLayer&&) = delete;

    /** @return whether the loader lists the layer this manifest describes **/
    static bool listed() {
        uint32_t count = 0;
        if (vkEnumerateInstanceLayerProperties(&count, nullptr) != VK_SUCCESS) {
            return false;
        }
        std::vector<VkLayerProperties> layers(count);
        if (vkEnumerateInstanceLayerProperties(&count, layers.data()) != VK_SUCCESS) {
            return false;
        }
        return std::ranges::any_of(layers, [](const VkLayerProperties& layer) {
            return std::string_view(layer.description) == DESCRIPTION;
        });
    }

    boost::filesystem::path root;
    std::array<std::optional<std::string>, NAMES.size()> before;
};

/** Keeps what the process's log says while it lives. **/
struct Heard final {
    explicit Heard(const v3d::log::Logger& logger) :
        log(logger.get()), sink(std::make_shared<spdlog::sinks::ostream_sink_mt>(text)) {
        log->sinks().push_back(sink);
    }

    ~Heard() {
        std::erase(log->sinks(), sink);
    }

    Heard(const Heard&) = delete;
    Heard& operator=(const Heard&) = delete;
    Heard(Heard&&) = delete;
    Heard& operator=(Heard&&) = delete;

    std::ostringstream text;
    std::shared_ptr<spdlog::logger> log;
    spdlog::sink_ptr sink;
};

BOOST_AUTO_TEST_SUITE(instance_test)

/**
 * The loader lists a layer from its manifest alone, and refuses the instance when the library
 * cannot be loaded. The instance is made without the layer, finds a device, and does not claim to
 * be validating.
 *
 * An elevated process on Windows ignores the variables, so the loader never lists this layer
 * there.
 **/
BOOST_AUTO_TEST_CASE(a_validation_layer_that_cannot_be_loaded_is_left_out) {
    const BrokenLayer layer;
    if (!BrokenLayer::listed()) {
        BOOST_TEST_MESSAGE("the loader ignores VK_LAYER_PATH in this process - this case asserts nothing");
        return;
    }

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const Heard heard(*logger);
    const boost::shared_ptr<v3d::render::realtime::vulkan::device::Instance> instance =
        boost::make_shared<v3d::render::realtime::vulkan::device::Instance>(logger, std::vector<const char*>());

    BOOST_REQUIRE(instance->handle() != VK_NULL_HANDLE);
    BOOST_TEST(!instance->validating());
    const v3d::render::realtime::vulkan::device::Device device(logger, instance);
    BOOST_CHECK(device.handle() != VK_NULL_HANDLE);

    const std::string said = heard.text.str();
    BOOST_TEST(said.find("[warning] Could not load VK_LAYER_KHRONOS_validation") != std::string::npos, said);
    BOOST_TEST(said.find("validation off") != std::string::npos, said);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
