/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Framed.h"

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/camera/Profile.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfStringAttribute.h>

#include <expected>
#include <fstream>
#include <ios>
#include <stop_token>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::test {

namespace {

namespace film = v3d::moya::film;

/** The samples along each axis of a pixel, whose product is what a pixel takes. **/
constexpr unsigned int SAMPLES = 16;

/** Render moya's scene on the CPU. **/
film::Snapshot rendered(const v3d::moya::scene::Scene& scene) {
    v3d::moya::device::CpuDevice device;
    return v3d::moya::integrate::render(device, scene, boost::make_shared<v3d::log::Logger>(), v3d::colour::Config()).value();
}

};  // namespace

Framed::Framed(const boost::filesystem::path& project, const std::string& name, int frame) :
    project_(project),
    name_(name),
    frame_(frame),
    document_(headless::saved(project)) {
    document_->goTo(frame);
    scene::RenderSettings settings = document_->scene()->renderSettings();
    settings.size = FRAMED_SIZE;
    settings.samples = SAMPLES;
    document_->scene()->renderSettings(settings);
}

const boost::shared_ptr<document::Document>& Framed::document() const noexcept {
    return document_;
}

v3d::type::camera::Profile Framed::shot() const {
    const scene::Scene& scene = *document_->scene();
    const boost::shared_ptr<scene::item::Camera> camera = scene::item::as<scene::item::Camera>(scene.named("Shot"));
    BOOST_REQUIRE(camera);
    return render::shotFrom(scene.evaluate(), camera, v3d::type::camera::Profile("view"));
}

film::Snapshot Framed::viewed() const {
    const scene::Scene& scene = *document_->scene();
    v3d::moya::scene::Scene made(v3d::moya::scene::kinds());
    render::SceneTranslator translator(&made);
    translator.update(scene, scene.evaluate(), shot(), render::RIBExportVisitor::Output{ .settings = scene.renderSettings() });
    made.apply();
    BOOST_TEST(translator.faults().empty());
    return rendered(made);
}

boost::filesystem::path Framed::rib() const {
    const boost::filesystem::path file = project_ / (name_ + ".rib");
    BOOST_REQUIRE(document_->exportRib(file, shot(), (project_ / (name_ + ".png")).generic_string()).has_value());
    return file;
}

film::Snapshot Framed::staged(const std::string& over) const {
    BOOST_REQUIRE(document_->exportScene(project_ / "exported.usda").has_value());
    // an export holds no render settings, so a stage over it asks for the samples RIB asks for
    const boost::filesystem::path stage = project_ / "sampled.usda";
    std::ofstream(stage.string(), std::ios::binary) << "#usda 1.0\n(\n    metersPerUnit = 1\n    subLayers = [@./exported.usda@]\n    timeCodesPerSecond = 24\n"
                                                       "    upAxis = \"Y\"\n)\n\ndef Scope \"Render\"\n{\n    def RenderSettings \"settings\"\n    {\n"
                                                       "        uniform int2 resolution = ("
                                                    << FRAMED_SIZE.x << ", " << FRAMED_SIZE.y << ")\n        int moya:samples = " << SAMPLES * SAMPLES
                                                    << "\n    }\n}\n" << over;
    return renderedBy(stage, { "--frame", std::to_string(frame_) });
}

film::Snapshot renderedRib(const boost::filesystem::path& file) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::scene::Scene made(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(made, logger);
    film::Snapshot picture;
    client.frame([&]() {
        made.apply();
        picture = rendered(made);
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> understood = reader.read(file.string(), &client);
    BOOST_REQUIRE_MESSAGE(understood.has_value(), (understood ? std::string() : understood.error().describe()));
    return picture;
}

film::Snapshot renderedBy(const boost::filesystem::path& file, const std::vector<std::string>& more) {
    const boost::filesystem::path checkpoint = boost::filesystem::path(file).replace_extension(".checkpoint.exr");
    std::vector<std::string> arguments{ "--silent", "--file", file.string(), "--output", boost::filesystem::path(file).replace_extension(".picture.exr").string(),
        "--checkpoint", checkpoint.string() };
    arguments.insert(arguments.end(), more.begin(), more.end());
    const std::stop_source never;
    BOOST_REQUIRE_EQUAL(render::runProgram(boost::filesystem::path(V3D_MOYA), arguments, never.get_token()), 0);

    const Imf::InputFile header(checkpoint.string().c_str());
    const auto* const fingerprint = header.header().findTypedAttribute<Imf::StringAttribute>("moya/fingerprint");
    BOOST_REQUIRE(fingerprint != nullptr);
    const std::expected<film::State, v3d::type::Failure> state =
        v3d::moya::output::readCheckpoint(checkpoint.string(), {}, std::stoull(fingerprint->value(), nullptr, 16));
    BOOST_REQUIRE_MESSAGE(state.has_value(), (state ? std::string() : state.error().describe()));
    v3d::moya::device::CpuDevice device;
    film::Film held(device, state->resolution, {});
    held.restore(*state);
    return held.snapshot();
}

float meansApart(const film::Snapshot& one, const film::Snapshot& other) {
    return film::sigmas(film::mean(one, glm::uvec2(0U), one.resolution), film::mean(other, glm::uvec2(0U), other.resolution));
}

void checkAlike(const film::Snapshot& one, const film::Snapshot& other) {
    const film::Furthest furthest = film::furthest(one, other);
    BOOST_TEST_MESSAGE("pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away, and the picture "
                                << meansApart(one, other));
    BOOST_TEST(furthest.sigmas < ALLOWED, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away");
    BOOST_TEST(furthest.unmeasured == 0U);
    BOOST_TEST(meansApart(one, other) < ALLOWED);
}

};  // namespace v3d::editor::test
